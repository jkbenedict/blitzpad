#include "lineopsdialog.h"
#include "lineops.h"
#include "prefs.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QSettings>
#include <QPushButton>
#include <QVBoxLayout>
#include <Qsci/qsciscintilla.h>

using Sci = QsciScintillaBase;

RemoveDuplicatesDialog::RemoveDuplicatesDialog(QsciScintilla *ed, QWidget *parent) : QDialog(parent), m_ed(ed)
{
    setWindowTitle(tr("Remove Duplicate Lines"));
    auto *lay = new QVBoxLayout(this);
    m_info = new QLabel;
    m_info->setWordWrap(true);
    lay->addWidget(m_info);

    m_all = new QCheckBox(tr("Remove &All  (A): remove every highlighted duplicate line at once"));
    m_one = new QCheckBox(tr("&One at a time  (O): go through them, confirming each one"));
    m_wrap = new QCheckBox(tr("&Wrap around  (W): after the end of the file, continue from the top"));
    m_blank = new QCheckBox(tr("Include &blank lines  (B)"));
    m_wrap->setChecked(Prefs::get("line-operations/wrap-around", true).toBool());
    m_blank->setChecked(Prefs::get("line-operations/include-blank-lines", false).toBool());
    for (QCheckBox *c : {m_all, m_one, m_wrap, m_blank}) lay->addWidget(c);
    auto *note = new QLabel(tr("The first copy of each line is kept. The search starts at the cursor line."));
    note->setWordWrap(true);
    QFont nf = note->font(); nf.setItalic(true); note->setFont(nf);
    lay->addWidget(note);

    // Remove All and One at a time are either/or.
    connect(m_all, &QCheckBox::toggled, this, [this](bool on) { if (on) m_one->setChecked(false); refresh(); });
    connect(m_one, &QCheckBox::toggled, this, [this](bool on) { if (on) m_all->setChecked(false); refresh(); });
    connect(m_blank, &QCheckBox::toggled, this, &RemoveDuplicatesDialog::refresh);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
    refresh();
}

RemoveDuplicatesDialog::~RemoveDuplicatesDialog() = default;

bool RemoveDuplicatesDialog::removeAll() const { return m_all->isChecked(); }
bool RemoveDuplicatesDialog::oneAtATime() const { return m_one->isChecked(); }
bool RemoveDuplicatesDialog::wrapAround() const { return m_wrap->isChecked(); }
bool RemoveDuplicatesDialog::includeBlank() const { return m_blank->isChecked(); }

void RemoveDuplicatesDialog::refresh()
{
    const QList<int> dups = LineOps::duplicateLines(m_ed, m_blank->isChecked());
    m_found = dups.size();
    LineOps::highlight(m_ed, dups);
    if (m_found == 0)
        m_info->setText(tr("No duplicate lines found."));
    else
        m_info->setText(tr("Found <b>%n duplicate line(s)</b>, highlighted in the editor. "
                           "Choose how to remove them:", nullptr, m_found));
    m_ok->setEnabled(m_found > 0 && (m_all->isChecked() || m_one->isChecked()));
}

void RemoveDuplicatesDialog::keyPressEvent(QKeyEvent *e)
{
    if (e->modifiers() == Qt::NoModifier) {
        switch (e->key()) {
        case Qt::Key_A: m_all->setChecked(!m_all->isChecked()); return;
        case Qt::Key_O: m_one->setChecked(!m_one->isChecked()); return;
        case Qt::Key_W: m_wrap->setChecked(!m_wrap->isChecked()); return;
        case Qt::Key_B: m_blank->setChecked(!m_blank->isChecked()); return;
        default: break;
        }
    }
    QDialog::keyPressEvent(e);   // Esc closes, Enter presses OK
}

static void showLine(QsciScintilla *ed, int line)
{
    LineOps::markCurrent(ed, line);
    ed->SendScintilla(Sci::SCI_ENSUREVISIBLEENFORCEPOLICY, line);
    ed->SendScintilla(Sci::SCI_GOTOLINE, line);
}

int RemoveDuplicatesDialog::run(QsciScintilla *ed, QWidget *parent)
{
    const int startLine = int(ed->SendScintilla(Sci::SCI_LINEFROMPOSITION, ed->SendScintilla(Sci::SCI_GETCURRENTPOS)));
    RemoveDuplicatesDialog dlg(ed, parent);
    const int rc = dlg.exec();
    Prefs::settings().setValue("line-operations/wrap-around", dlg.wrapAround());
    Prefs::settings().setValue("line-operations/include-blank-lines", dlg.includeBlank());
    if (rc != QDialog::Accepted || dlg.found() == 0) {
        LineOps::clearHighlight(ed);
        return -1;
    }
    const bool blank = dlg.includeBlank(), wrap = dlg.wrapAround();

    if (dlg.removeAll()) {
        const QList<int> order = LineOps::scanOrder(LineOps::duplicateLines(ed, blank), startLine, wrap);
        LineOps::clearHighlight(ed);
        LineOps::removeLines(ed, order);
        return order.size();
    }

    // One at a time: from the cursor line to the end, then (wrap around) from the
    // top back to where we started. Removing a line shifts the ones below it up.
    int removed = 0, visited = 0;
    int limit = startLine;                // phase 2 stops here
    bool stop = false;
    auto nextDup = [&](int from, int to) {
        for (int l : LineOps::duplicateLines(ed, blank)) if (l >= from && l < to) return l;
        return -1;
    };
    for (int phase = 0; phase < (wrap ? 2 : 1) && !stop; ++phase) {
        int p = phase == 0 ? startLine : 0;
        for (;;) {
            const int end = phase == 0 ? int(ed->SendScintilla(Sci::SCI_GETLINECOUNT)) : limit;
            const int line = nextDup(p, end);
            if (line < 0) break;
            LineOps::highlight(ed, LineOps::duplicateLines(ed, blank));
            showLine(ed, line);
            const int total = LineOps::duplicateLines(ed, blank).size();
            DuplicateStepDialog step(line, LineOps::firstCopyOf(ed, line),
                                     QString::fromUtf8(LineOps::lineText(ed, line)), ++visited, total, parent);
            step.exec();
            const auto c = step.choice();
            if (c == DuplicateStepDialog::Stop) { stop = true; break; }
            if (c == DuplicateStepDialog::Skip) { p = line + 1; continue; }
            if (c == DuplicateStepDialog::Remove) {
                LineOps::removeLines(ed, {line});
                ++removed;
                if (phase == 1) --limit;
                p = line;                       // the next line moved up into this one
                continue;
            }
            // Remove all remaining, in scan order, from this line on.
            QList<int> rest;
            for (int l : LineOps::duplicateLines(ed, blank)) {
                if (phase == 0 && (l >= line || (wrap && l < limit))) rest << l;
                if (phase == 1 && l >= line && l < limit) rest << l;
            }
            LineOps::removeLines(ed, rest);
            removed += rest.size();
            stop = true;
            break;
        }
    }
    LineOps::clearHighlight(ed);
    return removed;
}

// ---- One at a time ---------------------------------------------------------------

DuplicateStepDialog::DuplicateStepDialog(int line, int firstLine, const QString &text, int index, int total,
                                         QWidget *parent) : QDialog(parent)
{
    Q_UNUSED(index);
    setWindowTitle(tr("Remove Duplicate Line?"));
    auto *lay = new QVBoxLayout(this);
    QString shown = text.trimmed();
    if (shown.size() > 80) shown = shown.left(77) + "...";
    auto *lbl = new QLabel(tr("Line <b>%1</b> repeats line %2:<br><tt>%3</tt><br><br>%n duplicate line(s) left.",
                              nullptr, total)
                               .arg(line + 1).arg(firstLine + 1).arg(shown.toHtmlEscaped()));
    lbl->setWordWrap(true);
    lay->addWidget(lbl);
    auto *row = new QHBoxLayout;
    auto *rm = new QPushButton(tr("&Remove (R)"));
    auto *skip = new QPushButton(tr("&Skip (S)"));
    auto *rest = new QPushButton(tr("Remove &All Remaining (A)"));
    auto *stop = new QPushButton(tr("Stop (Esc)"));
    rm->setDefault(true);
    for (QPushButton *b : {rm, skip, rest, stop}) row->addWidget(b);
    lay->addLayout(row);
    connect(rm, &QPushButton::clicked, this, [this] { choose(Remove); });
    connect(skip, &QPushButton::clicked, this, [this] { choose(Skip); });
    connect(rest, &QPushButton::clicked, this, [this] { choose(RemoveRest); });
    connect(stop, &QPushButton::clicked, this, [this] { choose(Stop); });
}

void DuplicateStepDialog::keyPressEvent(QKeyEvent *e)
{
    if (e->modifiers() == Qt::NoModifier) {
        switch (e->key()) {
        case Qt::Key_R: case Qt::Key_Y: choose(Remove); return;
        case Qt::Key_S: case Qt::Key_N: choose(Skip); return;
        case Qt::Key_A: choose(RemoveRest); return;
        case Qt::Key_Escape: choose(Stop); return;
        default: break;
        }
    }
    QDialog::keyPressEvent(e);
}
