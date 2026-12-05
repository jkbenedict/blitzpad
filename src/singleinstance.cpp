#include "singleinstance.h"

#include <QDir>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>
#include <memory>
#include <unistd.h>

// Message: "BLITZPAD-OPEN\n" then one absolute path per line, then an empty line.
// The running instance answers "OK\n" once it has the list.
static const QByteArray kHeader = "BLITZPAD-OPEN\n";

SingleInstance::SingleInstance(QObject *parent) : QObject(parent) {}

QString SingleInstance::socketName()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty()) dir = QDir::tempPath();
    return dir + QStringLiteral("/blitzpad-%1.sock").arg(getuid());
}

bool SingleInstance::sendToRunning(const QStringList &files, const QString &name, int timeoutMs)
{
    QLocalSocket sock;
    sock.connectToServer(name);
    if (!sock.waitForConnected(timeoutMs))
        return false;
    QByteArray msg = kHeader;
    for (const QString &f : files) {
        const QString abs = QFileInfo(f).absoluteFilePath();
        if (abs.contains(QLatin1Char('\n'))) continue; // can't be sent; very unlikely
        msg += abs.toUtf8() + '\n';
    }
    msg += '\n';
    sock.write(msg);
    if (!sock.waitForBytesWritten(timeoutMs))
        return false;
    // Wait for the answer, so a hung or dying instance doesn't swallow the files.
    QByteArray reply;
    while (!reply.contains('\n')) {
        if (!sock.waitForReadyRead(timeoutMs * 3)) return false;
        reply += sock.readAll();
    }
    return reply.startsWith("OK");
}

bool SingleInstance::listen(const QString &name)
{
    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(name)) {
        // Nobody answered on it (sendToRunning failed first), so it's left over.
        QLocalServer::removeServer(name);
        if (!m_server->listen(name))
            return false;
    }
    connect(m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *sock = m_server->nextPendingConnection()) {
            connect(sock, &QLocalSocket::disconnected, sock, &QObject::deleteLater);
            auto buf = std::make_shared<QByteArray>();
            connect(sock, &QLocalSocket::readyRead, this, [this, sock, buf] {
                *buf += sock->readAll();
                if (!buf->endsWith("\n\n") && *buf != kHeader + '\n') return; // not all there yet
                if (!buf->startsWith(kHeader)) { sock->disconnectFromServer(); return; }
                QStringList files;
                for (const QByteArray &line : buf->mid(kHeader.size()).split('\n'))
                    if (!line.isEmpty()) files << QString::fromUtf8(line);
                buf->clear();
                sock->write("OK\n");
                sock->flush();
                emit filesReceived(files);
            });
        }
    });
    return true;
}
