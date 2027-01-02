// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

struct Hunhandle;

// Spelling, in this process (Hunspell and its .dic/.aff dictionaries), with
// a personal dictionary of added words kept with QtFugue's data.  Built
// without Hunspell, it has no dictionaries and finds nothing wrong.
class SpellChecker : public QObject {
    Q_OBJECT
public:
    explicit SpellChecker(QObject *parent = nullptr);
    ~SpellChecker() override;

    static bool builtIn();	// built with Hunspell
    // folders searched for dictionaries, and the languages found in them
    static QStringList dictionaryDirectories();
    static QStringList availableLanguages();	// e.g. en_US, de_DE
    static QString personalDictionaryPath();

    // the system's language when there's a dictionary for it, else
    // en_US, else the first there is
    bool load(const QString &language = QString());
    bool isReady() const { return m_handle != nullptr; }
    QString language() const { return m_language; }

    bool check(const QString &word) const;
    QStringList suggest(const QString &word, int max = 8) const;
    void addToDictionary(const QString &word);	// for good
    void ignore(const QString &word);	// until QtFugue closes

    struct Word {
        int start = 0;
        int length = 0;
        QString text;
    };
    // The words to check in typed text: not in tf commands (lines starting
    // with /), web links, or words with digits.
    static QList<Word> words(const QString &text);
    QList<Word> misspelled(const QString &text) const;

signals:
    void dictionaryChanged();	// a dictionary loaded, or a word was added or ignored

private:
    QByteArray encode(const QString &s) const;
    QString decode(const char *s) const;

    Hunhandle *m_handle = nullptr;
    QString m_language;
    const char16_t *m_encoding = nullptr;	// the dictionary's: see DictionaryEncoding
    QSet<QString> m_ignored;
};
