#include "lineops.h"

#include <QHash>
#include <QSet>
#include <Qsci/qsciscintilla.h>
#include <algorithm>

namespace LineOps {
using Sci = QsciScintillaBase;

// Scintilla markers used for the highlight (BlitzPad uses no others this high).
constexpr int kDupMarker = 21;
constexpr int kCurMarker = 22;

QByteArray lineText(QsciScintilla *ed, int line)
{
    const long start = ed->SendScintilla(Sci::SCI_POSITIONFROMLINE, line);
    const long end = ed->SendScintilla(Sci::SCI_GETLINEENDPOSITION, line);
    if (end <= start) return QByteArray();
    QByteArray buf(int(end - start) + 1, '\0');
    ed->SendScintilla(Sci::SCI_GETTEXTRANGE, start, end, buf.data());
    buf.resize(int(end - start));
    return buf;
}

static bool isBlank(const QByteArray &t)
{
    for (char c : t) if (c != ' ' && c != '\t') return false;
    return true;
}

QList<int> duplicateLines(QsciScintilla *ed, bool includeBlank)
{
    QList<int> out;
    QSet<QByteArray> seen;
    const int n = int(ed->SendScintilla(Sci::SCI_GETLINECOUNT));
    for (int i = 0; i < n; ++i) {
        const QByteArray t = lineText(ed, i);
        // The empty last "line" after a final newline is not a real line.
        if (i == n - 1 && t.isEmpty()) break;
        if (!includeBlank && isBlank(t)) continue;
        if (seen.contains(t)) out << i;
        else seen.insert(t);
    }
    return out;
}

QList<int> scanOrder(const QList<int> &lines, int startLine, bool wrapAround)
{
    QList<int> sorted = lines;
    std::sort(sorted.begin(), sorted.end());
    QList<int> out;
    for (int l : sorted) if (l >= startLine) out << l;
    if (wrapAround)
        for (int l : sorted) if (l < startLine) out << l;
    return out;
}

void removeLines(QsciScintilla *ed, QList<int> lines)
{
    std::sort(lines.begin(), lines.end(), std::greater<int>());
    lines.erase(std::unique(lines.begin(), lines.end()), lines.end());
    ed->SendScintilla(Sci::SCI_BEGINUNDOACTION);
    for (int line : lines) {
        const int count = int(ed->SendScintilla(Sci::SCI_GETLINECOUNT));
        long from = ed->SendScintilla(Sci::SCI_POSITIONFROMLINE, line);
        long to;
        if (line + 1 < count) {
            to = ed->SendScintilla(Sci::SCI_POSITIONFROMLINE, line + 1);      // the line and its ending
        } else {
            to = ed->SendScintilla(Sci::SCI_GETLENGTH);                      // last line: take the ending before it
            if (line > 0) from = ed->SendScintilla(Sci::SCI_GETLINEENDPOSITION, line - 1);
        }
        if (to > from) ed->SendScintilla(Sci::SCI_DELETERANGE, from, to - from);
    }
    ed->SendScintilla(Sci::SCI_ENDUNDOACTION);
}

int firstCopyOf(QsciScintilla *ed, int line)
{
    const QByteArray t = lineText(ed, line);
    for (int i = 0; i < line; ++i)
        if (lineText(ed, i) == t) return i;
    return -1;
}

static void defineMarkers(QsciScintilla *ed)
{
    ed->SendScintilla(Sci::SCI_MARKERDEFINE, kDupMarker, Sci::SC_MARK_BACKGROUND);
    ed->SendScintilla(Sci::SCI_MARKERSETBACK, kDupMarker, QColor(255, 224, 138));     // soft amber
    ed->SendScintilla(Sci::SCI_MARKERSETALPHA, kDupMarker, 256);   // 256 = opaque, drawn under the text
    ed->SendScintilla(Sci::SCI_MARKERDEFINE, kCurMarker, Sci::SC_MARK_BACKGROUND);
    ed->SendScintilla(Sci::SCI_MARKERSETBACK, kCurMarker, QColor(255, 138, 101));     // stronger orange
    ed->SendScintilla(Sci::SCI_MARKERSETALPHA, kCurMarker, 256);
}

void highlight(QsciScintilla *ed, const QList<int> &lines)
{
    defineMarkers(ed);
    ed->SendScintilla(Sci::SCI_MARKERDELETEALL, kDupMarker);
    for (int l : lines) ed->SendScintilla(Sci::SCI_MARKERADD, l, kDupMarker);
}

void markCurrent(QsciScintilla *ed, int line)
{
    defineMarkers(ed);
    ed->SendScintilla(Sci::SCI_MARKERDELETEALL, kCurMarker);
    if (line >= 0) ed->SendScintilla(Sci::SCI_MARKERADD, line, kCurMarker);
}

void clearHighlight(QsciScintilla *ed)
{
    ed->SendScintilla(Sci::SCI_MARKERDELETEALL, kDupMarker);
    ed->SendScintilla(Sci::SCI_MARKERDELETEALL, kCurMarker);
}

}
