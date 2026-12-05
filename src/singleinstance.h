#pragma once

#include <QObject>
#include <QStringList>

class QLocalServer;

// One blitzpad per user: the first one started listens on a per-user socket
// (in $XDG_RUNTIME_DIR, else /tmp); a later start hands its files to it and exits,
// so they open as new tabs in the window that is already running.
// Turned off with [startup] single-instance=false, or --new-instance on the command line.
class SingleInstance : public QObject
{
    Q_OBJECT
public:
    explicit SingleInstance(QObject *parent = nullptr);

    // The socket path for this user (or the given name, for tests).
    static QString socketName();

    // Sends the files (made absolute here) to a running blitzpad. Returns true if one
    // took them, so this process can exit. An empty list just brings it to the front.
    static bool sendToRunning(const QStringList &files, const QString &name = socketName(), int timeoutMs = 1000);

    // Starts listening, clearing a stale socket left by a crashed blitzpad. False if it
    // couldn't (the editor still works, just without the hand-over).
    bool listen(const QString &name = socketName());

signals:
    // Absolute paths from another start; empty means "just come to the front".
    void filesReceived(const QStringList &files);

private:
    QLocalServer *m_server = nullptr;
};
