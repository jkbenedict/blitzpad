#pragma once

#include <QDialog>

class QCheckBox;
class QLabel;
class QPushButton;
class QsciScintilla;

// Edit > Line Operations > Remove Duplicate Lines...
// Duplicate lines are highlighted while it is open. Plain keys work:
// A = Remove All, O = One at a time, W = Wrap around, B = include blank lines,
// Enter = OK, Esc = close.
class RemoveDuplicatesDialog : public QDialog {
    Q_OBJECT
public:
    RemoveDuplicatesDialog(QsciScintilla *ed, QWidget *parent = nullptr);
    ~RemoveDuplicatesDialog() override;

    bool removeAll() const;
    bool oneAtATime() const;
    bool wrapAround() const;
    bool includeBlank() const;
    int found() const { return m_found; }

    // Runs the whole thing on `ed`: dialog, then removal. Returns how many lines
    // were removed, or -1 if the dialog was closed.
    static int run(QsciScintilla *ed, QWidget *parent);

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    void refresh();

    QsciScintilla *m_ed;
    QLabel *m_info;
    QCheckBox *m_all;
    QCheckBox *m_one;
    QCheckBox *m_wrap;
    QCheckBox *m_blank;
    QPushButton *m_ok;
    int m_found = 0;
};

// One-at-a-time question: Remove (R / Y), Skip (S / N), Remove All Remaining (A),
// Stop (Esc).
class DuplicateStepDialog : public QDialog {
    Q_OBJECT
public:
    enum Choice { Remove, Skip, RemoveRest, Stop };
    DuplicateStepDialog(int line, int firstLine, const QString &text, int index, int total, QWidget *parent);
    Choice choice() const { return m_choice; }

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    void choose(Choice c) { m_choice = c; accept(); }
    Choice m_choice = Stop;
};
