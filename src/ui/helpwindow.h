// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDialog>
#include <QList>
#include <QString>

class QLabel;
class QLineEdit;
class QPushButton;
class QTextBrowser;
class QTextDocument;
class QUrl;

// QtFugue's own help: the Markdown files in docs/, built into the program.
// Links go between them and to their headings; web links open in the
// browser.
class HelpWindow : public QDialog {
    Q_OBJECT
public:
    explicit HelpWindow(QWidget *parent = nullptr);

    // page: "help.md" or "scripting.md"; heading: as in a link to it
    // ("the-window"), or empty for the top.  False if there is no such place.
    bool showPage(const QString &page, const QString &heading = QString());
    QString page() const { return m_at.page; }

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Place {
        QString page;
        int scroll = 0;
    };
    bool load(const QString &page);
    int headingTop(const QString &heading) const;	// -1 if there is none
    void follow(const QUrl &url);
    void go(QList<Place> *from, QList<Place> *to);
    void find(bool backward);
    void updateButtons();

    QTextBrowser *m_text;
    QTextDocument *m_doc = nullptr;	// the page
    QPushButton *m_backButton, *m_forwardButton;
    QLineEdit *m_find;
    QLabel *m_status;
    Place m_at;
    QList<Place> m_back, m_forward;
};
