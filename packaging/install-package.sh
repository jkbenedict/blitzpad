#!/bin/bash
# Installs a blitzpad .deb, .rpm or .src.rpm, together with everything it needs.
#
#   bash packaging/install-package.sh [package-file] [-y]
#
# With no file it uses the newest blitzpad package in the current folder, the folder
# above this one, or ~/Downloads. It lists the packages that are missing, asks once,
# and installs them and blitzpad with sudo:
#   .deb      apt fetches the missing dependencies (Qt 6, QScintilla...). It also repairs
#             a half-installed blitzpad left behind by `dpkg -i`, which can't fetch them.
#   .rpm      dnf fetches the missing dependencies (Qt 6 from AppStream). On AlmaLinux /
#             Rocky / RHEL it offers to enable EPEL first, for 7-Zip (Save Compressed).
#   .src.rpm  installs the build tools (enabling CRB on AlmaLinux / Rocky / RHEL), builds
#             the .rpm with rpmbuild, then installs it as above.
set -euo pipefail

ASSUME_YES=0
FILE=""
for arg in "$@"; do
    case "$arg" in
        -y|--yes) ASSUME_YES=1 ;;
        -h|--help) sed -n '2,15p' "$0"; exit 0 ;;
        *) FILE="$arg" ;;
    esac
done

bold() { printf '\033[1m%s\033[0m\n' "$*"; }
ask() {
    if [ "$ASSUME_YES" = 1 ]; then echo "$1 [Y/n] y"; return 0; fi
    if [ ! -t 0 ]; then echo "$1 [Y/n] n (no terminal, use -y to answer yes)"; return 1; fi
    local reply
    read -r -p "$1 [Y/n] " reply
    case "${reply:-y}" in [Yy]*) return 0 ;; *) return 1 ;; esac
}
as_root() {
    if [ "$(id -u)" = 0 ]; then "$@"
    elif command -v sudo >/dev/null; then sudo "$@"
    else echo "sudo isn't installed. Run this as root, or install sudo first."; return 1
    fi
}

# ---- Find the package --------------------------------------------------------
here="$(cd "$(dirname "$0")" && pwd)"
if [ -z "$FILE" ]; then
    if command -v apt-get >/dev/null; then pattern='blitzpad_*.deb'
    else pattern='blitzpad-*.rpm'; fi
    FILE=$(ls -t ./$pattern "$here"/../$pattern "$here"/../../$pattern ~/Downloads/$pattern 2>/dev/null | head -n1 || true)
    [ -n "$FILE" ] || { echo "No blitzpad package found. Give its path: bash $0 path/to/package"; exit 1; }
fi
[ -f "$FILE" ] || { echo "Not found: $FILE"; exit 1; }
FILE="$(cd "$(dirname "$FILE")" && pwd)/$(basename "$FILE")"   # apt needs a path, not a bare name
bold "Package: $FILE"

# ---- Red Hat family helpers --------------------------------------------------
OS_ID=""; OS_MAJOR=""
[ -r /etc/os-release ] && { . /etc/os-release; OS_ID="${ID:-}"; OS_MAJOR="${VERSION_ID%%.*}"; }
is_el() { case "$OS_ID" in almalinux|rocky|rhel|centos|ol|circle|eurolinux|navy) return 0 ;; esac; return 1; }
enable_epel() {
    rpm -q epel-release >/dev/null 2>&1 && return 0
    is_el || return 0
    ask "Enable EPEL too? It has 7-Zip, which Save Compressed uses." || return 0
    as_root dnf install -y epel-release \
      || as_root dnf install -y "https://dl.fedoraproject.org/pub/epel/epel-release-latest-$OS_MAJOR.noarch.rpm" \
      || echo "Couldn't enable EPEL; carrying on without 7-Zip."
}
enable_crb() {
    is_el || return 0
    dnf repolist --enabled 2>/dev/null | grep -qiE '^(crb|powertools|codeready-builder|ol[0-9]+_codeready_builder)' && return 0
    bold "Enabling CRB (CodeReady Builder), which Qt's development files come from..."
    if [ "$OS_ID" = rhel ] && command -v subscription-manager >/dev/null; then
        as_root subscription-manager repos --enable "codeready-builder-for-rhel-$OS_MAJOR-$(uname -m)-rpms"
    elif [ "$OS_ID" = ol ]; then
        as_root dnf config-manager --set-enabled "ol${OS_MAJOR}_codeready_builder"
    else
        as_root dnf install -y dnf-plugins-core >/dev/null
        as_root dnf config-manager --set-enabled crb
    fi
}

# ---- Install -------------------------------------------------------------------
case "$FILE" in
  *.deb)
    command -v apt-get >/dev/null || { echo "A .deb needs apt (Zorin, Ubuntu, Debian, Mint)."; exit 1; }
    as_root apt-get update -qq || echo "apt-get update had problems; carrying on."
    # Dry run: which packages would apt add?
    missing=$(apt-get install --simulate "$FILE" 2>/dev/null | sed -n 's/^Inst \([^ ]*\) .*/\1/p' | grep -vx blitzpad || true)
    if [ -n "$missing" ]; then
        echo "blitzpad needs these packages, which aren't installed yet:"
        printf '    %s\n' $missing
        ask "Install them and blitzpad now with sudo?" || { echo "Nothing installed."; exit 1; }
    else
        echo "Everything blitzpad needs is already installed."
        ask "Install blitzpad now with sudo?" || { echo "Nothing installed."; exit 1; }
    fi
    as_root apt-get install -y "$FILE"
    ;;
  *.src.rpm)
    command -v dnf >/dev/null || { echo "A .src.rpm needs dnf (AlmaLinux, Rocky, RHEL, Fedora)."; exit 1; }
    echo "This is a source package: it is built into an installable .rpm first."
    ask "Install the build tools (rpm-build, compiler, CMake, Qt 6 headers) with sudo?" || { echo "Nothing installed."; exit 1; }
    enable_crb
    as_root dnf install -y rpm-build dnf-plugins-core
    as_root dnf builddep -y "$FILE"
    top=$(mktemp -d); trap 'rm -rf "$top"' EXIT
    bold "Building the .rpm (a few minutes)..."
    rpmbuild --define "_topdir $top" --rebuild "$FILE" >"$top/build.log" 2>&1 \
      || { tail -n 30 "$top/build.log"; echo "rpmbuild failed (see above)."; exit 1; }
    rpm=$(ls "$top"/RPMS/*/blitzpad-[0-9]*.rpm | head -n1)
    cp "$rpm" "$(dirname "$FILE")/" && echo "Built $(dirname "$FILE")/$(basename "$rpm")"
    enable_epel
    as_root dnf install -y "$rpm"
    ;;
  *.rpm)
    command -v dnf >/dev/null || { echo "An .rpm needs dnf (AlmaLinux, Rocky, RHEL, Fedora)."; exit 1; }
    enable_epel
    # dnf lists every missing dependency and asks before installing (unless -y).
    if [ "$ASSUME_YES" = 1 ]; then as_root dnf install -y "$FILE"; else as_root dnf install "$FILE"; fi
    ;;
  *) echo "Not a .deb, .rpm or .src.rpm: $FILE"; exit 1 ;;
esac
echo
bold "blitzpad is installed. Start it from the applications menu, or run: blitzpad"
