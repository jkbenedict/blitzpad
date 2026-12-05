#include "mainwindow.h"
#include "editor.h"
#include "prefs.h"
#include "singleinstance.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QIcon>
#include <QTimer>
#include <cstdio>
#include <cstring>

int main(int argc, char *argv[])
{
    // Checked before QApplication so it works without a display.
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0) {
            std::printf("blitzpad %s\n", BLITZPAD_VERSION);
            return 0;
        }
    }

    QElapsedTimer startup;
    startup.start();

    QApplication app(argc, argv);
    QApplication::setOrganizationName("blitzpad");
    QApplication::setApplicationName("blitzpad");
    QApplication::setApplicationVersion(BLITZPAD_VERSION);
    // Links windows to blitzpad.desktop, so GNOME/KDE show the right icon in the
    // dock and taskbar (needed on Wayland).
    QGuiApplication::setDesktopFileName(QStringLiteral("blitzpad"));
    QIcon icon = QIcon::fromTheme(QStringLiteral("blitzpad"));
    if (icon.isNull()) { // not installed yet: use the copy built into the program
        for (int s : {16, 24, 32, 48, 64, 128, 256})
            icon.addFile(QStringLiteral(":/icons/blitzpad-%1.png").arg(s), QSize(s, s));
    }
    QApplication::setWindowIcon(icon);

    // --startup-time: print how long it took until the window was drawn
    // with all files loaded, then quit. Used to keep an eye on speed.
    QStringList files = QApplication::arguments().mid(1);
    const bool timing = files.removeAll("--startup-time") > 0;
    const bool newInstance = files.removeAll("--new-instance") > 0;

    // Make sure ~/.blitzpad/ and its files exist before anything reads them.
    Prefs::ensureConfig();

    // Already running for this user? Hand the files to it (new tabs there) and quit.
    SingleInstance single;
    const bool useSingle = !timing && !newInstance
                           && Prefs::get("startup/single-instance", true).toBool();
    if (useSingle && SingleInstance::sendToRunning(files))
        return 0;

    MainWindow w;
    if (files.isEmpty())
        w.newTab();
    for (const QString &f : files)
        w.openFile(f);
    w.show();

    if (useSingle) {
        QObject::connect(&single, &SingleInstance::filesReceived, &w, [&w](const QStringList &list) {
            for (const QString &f : list)
                w.openFile(f);
            if (w.isMinimized()) w.showNormal();
            w.raise();
            w.activateWindow();
        });
        single.listen();
    }

    if (timing) {
        QTimer::singleShot(0, &app, [&] {
            std::printf("startup: %lld ms\n", static_cast<long long>(startup.elapsed()));
            std::fflush(stdout);
            QApplication::exit(0);
        });
    }
    return app.exec();
}
