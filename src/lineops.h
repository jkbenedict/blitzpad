#pragma once

#include <QByteArray>
#include <QList>

class QsciScintilla;

// Edit > Line Operations. The logic here works on any QsciScintilla, so it
// can be tested without the main window.
namespace LineOps {

// A duplicate is a line whose exact text already appeared on an earlier line;
// the first copy is always kept. Blank (empty or whitespace-only) lines are
// skipped unless includeBlank is true.
QList<int> duplicateLines(QsciScintilla *ed, bool includeBlank = false);

// The order to visit `lines` in: from startLine to the end of the file, then,
// with wrapAround, from the top of the file back down to startLine.
QList<int> scanOrder(const QList<int> &lines, int startLine, bool wrapAround);

// Removes whole lines (any order), as a single undo step.
void removeLines(QsciScintilla *ed, QList<int> lines);

// The first line (before `line`) with the same text, or -1.
int firstCopyOf(QsciScintilla *ed, int line);

// Line highlighting used while the dialog is open.
void highlight(QsciScintilla *ed, const QList<int> &lines);
void markCurrent(QsciScintilla *ed, int line);   // -1 clears
void clearHighlight(QsciScintilla *ed);

QByteArray lineText(QsciScintilla *ed, int line);   // without its line ending
}
