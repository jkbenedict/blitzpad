// Tests for Edit > Line Operations. Run: ctest --test-dir build
#include "../src/lineops.h"

#include <QApplication>
#include <Qsci/qsciscintilla.h>
#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)
using Sci = QsciScintillaBase;

static QByteArray doc(QsciScintilla &ed)
{
    const long len = ed.SendScintilla(Sci::SCI_GETLENGTH);
    return QByteArray(reinterpret_cast<const char *>(ed.SendScintilla(Sci::SCI_GETCHARACTERPOINTER)), len);
}
static void setDoc(QsciScintilla &ed, const QByteArray &t)
{
    ed.SendScintilla(Sci::SCI_SETTEXT, (unsigned long)0, t.constData());
}

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    QsciScintilla ed;
    ed.setUtf8(true);

    // Finding duplicates: the first copy stays, blank lines are skipped by default.
    setDoc(ed, "a\nb\na\n\nc\nb\n\na\n");
    CHECK(LineOps::duplicateLines(&ed) == QList<int>({2, 5, 7}));
    CHECK(LineOps::duplicateLines(&ed, true) == QList<int>({2, 5, 6, 7}));
    CHECK(LineOps::firstCopyOf(&ed, 5) == 1);
    CHECK(LineOps::firstCopyOf(&ed, 0) == -1);

    // Exact text: case and trailing spaces matter.
    setDoc(ed, "x\nX\nx \nx");
    CHECK(LineOps::duplicateLines(&ed) == QList<int>({3}));

    // Scan order: from the cursor line to the end, then wrap around to the top.
    CHECK(LineOps::scanOrder({2, 5, 7}, 4, false) == QList<int>({5, 7}));
    CHECK(LineOps::scanOrder({2, 5, 7}, 4, true) == QList<int>({5, 7, 2}));
    CHECK(LineOps::scanOrder({7, 2, 5}, 0, true) == QList<int>({2, 5, 7}));

    // Removing all.
    setDoc(ed, "a\nb\na\n\nc\nb\n\na\n");
    LineOps::removeLines(&ed, LineOps::duplicateLines(&ed));
    CHECK(doc(ed) == "a\nb\n\nc\n\n");

    // A duplicate on the last line with no newline after it.
    setDoc(ed, "one\ntwo\none");
    LineOps::removeLines(&ed, LineOps::duplicateLines(&ed));
    CHECK(doc(ed) == "one\ntwo");

    // Without wrap, lines above the cursor are left alone.
    setDoc(ed, "a\na\nb\na\nb\n");
    LineOps::removeLines(&ed, LineOps::scanOrder(LineOps::duplicateLines(&ed), 2, false));
    CHECK(doc(ed) == "a\na\nb\n");
    setDoc(ed, "a\na\nb\na\nb\n");
    LineOps::removeLines(&ed, LineOps::scanOrder(LineOps::duplicateLines(&ed), 2, true));
    CHECK(doc(ed) == "a\nb\n");

    // One undo step brings everything back.
    setDoc(ed, "a\nb\na\nb\n");
    ed.SendScintilla(Sci::SCI_EMPTYUNDOBUFFER);
    LineOps::removeLines(&ed, LineOps::duplicateLines(&ed));
    CHECK(doc(ed) == "a\nb\n");
    ed.SendScintilla(Sci::SCI_UNDO);
    CHECK(doc(ed) == "a\nb\na\nb\n");

    // Windows line endings.
    setDoc(ed, "a\r\nb\r\na\r\n");
    LineOps::removeLines(&ed, LineOps::duplicateLines(&ed));
    CHECK(doc(ed) == "a\r\nb\r\n");

    // Highlighting can be added and cleared.
    setDoc(ed, "a\na\n");
    LineOps::highlight(&ed, {1});
    CHECK(ed.SendScintilla(Sci::SCI_MARKERGET, 1) != 0);
    LineOps::clearHighlight(&ed);
    CHECK(ed.SendScintilla(Sci::SCI_MARKERGET, 1) == 0);

    if (failures == 0) std::printf("lineops: all tests passed\n");
    return failures == 0 ? 0 : 1;
}
