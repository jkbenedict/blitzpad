// Tests for the single-instance hand-over. Run: ctest --test-dir build
#include "../src/singleinstance.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <atomic>
#include <cstdio>
#include <thread>
#include <unistd.h>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

// Runs sendToRunning on another thread while this one serves the socket.
static bool sendWhileServing(const QStringList &files, const QString &name)
{
    std::atomic<int> result{-1};
    std::thread t([&] { result = SingleInstance::sendToRunning(files, name) ? 1 : 0; });
    QElapsedTimer timer; timer.start();
    while (result < 0 && timer.elapsed() < 10000)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    t.join();
    return result == 1;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir tmp;
    const QString name = tmp.path() + "/test.sock";

    // Nothing listening: the caller must start its own window.
    CHECK(!SingleInstance::sendToRunning({"a.txt"}, name, 200));

    // A stale socket file (crashed instance) is replaced, not fatal.
    { QFile f(name); f.open(QIODevice::WriteOnly); }
    SingleInstance server;
    CHECK(server.listen(name));

    QList<QStringList> got;
    QObject::connect(&server, &SingleInstance::filesReceived, [&](const QStringList &l) { got << l; });

    // Relative paths arrive absolute; spaces and non-ASCII survive.
    QDir::setCurrent(tmp.path());
    CHECK(sendWhileServing({"one.c", "/x/two words.txt", "/x/ünï.md"}, name));
    CHECK(got.size() == 1);
    if (got.size() == 1) {
        CHECK(got[0] == QStringList({tmp.path() + "/one.c", "/x/two words.txt", "/x/ünï.md"}));
    }

    // No files: still accepted (brings the window forward), with an empty list.
    CHECK(sendWhileServing({}, name));
    CHECK(got.size() == 2 && got.value(1).isEmpty());

    // A second hand-over on the same server works too.
    CHECK(sendWhileServing({"/x/three"}, name));
    CHECK(got.size() == 3 && got.value(2) == QStringList({"/x/three"}));

    // The per-user name includes the user id.
    CHECK(SingleInstance::socketName().endsWith(QString("blitzpad-%1.sock").arg(getuid())));

    std::printf(failures ? "%d failure(s)\n" : "All single-instance tests passed\n", failures);
    return failures ? 1 : 0;
}
