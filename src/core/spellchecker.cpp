// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spellchecker.h"

#include "links.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QLocale>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QStringEncoder>
#include <QTextBoundaryFinder>
#include <QTextStream>

#if QTFUGUE_HUNSPELL
#if __has_include(<hunspell/hunspell.h>)
#include <hunspell/hunspell.h>
#else	// pkg-config gives the folder it is in (Homebrew's isn't searched otherwise)
#include <hunspell.h>
#endif
#endif

SpellChecker::SpellChecker(QObject *parent) : QObject(parent) {}

SpellChecker::~SpellChecker()
{
#if QTFUGUE_HUNSPELL
    if (m_handle)
        Hunspell_destroy(m_handle);
#endif
}

bool SpellChecker::builtIn()
{
    return QTFUGUE_HUNSPELL;
}

QStringList SpellChecker::dictionaryDirectories()
{
    QStringList dirs;
    // DICPATH, as Hunspell's own tools use it
    const QString env = qEnvironmentVariable("DICPATH");
    if (!env.isEmpty())
        dirs += env.split(QDir::listSeparator(), Qt::SkipEmptyParts);
    // installed by the user, or shipped with QtFugue (Windows, macOS)
    dirs << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            + QStringLiteral("/dictionaries");
    const QString app = QCoreApplication::applicationDirPath();
    dirs << app + QStringLiteral("/dictionaries") << app + QStringLiteral("/../Resources/dictionaries")
         << app + QStringLiteral("/../share/qtfugue/dictionaries");
#if defined(Q_OS_MACOS)
    dirs << QDir::homePath() + QStringLiteral("/Library/Spelling")
         << QStringLiteral("/Library/Spelling");
#elif !defined(Q_OS_WIN)
    dirs << QDir::homePath() + QStringLiteral("/.local/share/hunspell")
         << QStringLiteral("/usr/local/share/hunspell") << QStringLiteral("/usr/share/hunspell")
         << QStringLiteral("/usr/share/myspell") << QStringLiteral("/usr/share/myspell/dicts");
#endif
    return dirs;
}

static QString findDictionary(const QString &language)
{
    for (const QString &d : SpellChecker::dictionaryDirectories()) {
        const QString base = d + QLatin1Char('/') + language;
        if (QFile::exists(base + QStringLiteral(".dic")) && QFile::exists(base + QStringLiteral(".aff")))
            return base;
    }
    return QString();
}

QStringList SpellChecker::availableLanguages()
{
    QStringList langs;
    for (const QString &d : dictionaryDirectories()) {
        const QStringList dics = QDir(d).entryList({QStringLiteral("*.dic")}, QDir::Files);
        for (const QString &f : dics) {
            const QString lang = f.chopped(4);
            // hyph_*, th_*: hyphenation and thesaurus files, not dictionaries
            if (!langs.contains(lang) && QFile::exists(d + QLatin1Char('/') + lang + QStringLiteral(".aff")))
                langs << lang;
        }
    }
    langs.sort();
    return langs;
}

QString SpellChecker::personalDictionaryPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/dictionary.txt");
}

bool SpellChecker::load(const QString &language)
{
#if QTFUGUE_HUNSPELL
    QStringList tries;
    if (!language.isEmpty())
        tries << language;
    tries << QLocale::system().name() << QStringLiteral("en_US");
    tries += availableLanguages();
    QString base;
    for (const QString &l : std::as_const(tries)) {
        base = findDictionary(l);
        if (!base.isEmpty()) {
            m_language = l;
            break;
        }
    }
    if (m_handle) {
        Hunspell_destroy(m_handle);
        m_handle = nullptr;
    }
    if (base.isEmpty()) {
        m_language.clear();
        emit dictionaryChanged();
        return false;
    }
    m_handle = Hunspell_create(QFile::encodeName(base + QStringLiteral(".aff")).constData(),
                               QFile::encodeName(base + QStringLiteral(".dic")).constData());
    if (!m_handle) {
        m_language.clear();
        emit dictionaryChanged();
        return false;
    }
    m_encoding = Hunspell_get_dic_encoding(m_handle);
    // the words added before
    QFile f(personalDictionaryPath());
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&f);
        in.setEncoding(QStringConverter::Utf8);
        QString w;
        while (in.readLineInto(&w))
            if (!w.trimmed().isEmpty())
                Hunspell_add(m_handle, encode(w.trimmed()).constData());
    }
    emit dictionaryChanged();
    return true;
#else
    Q_UNUSED(language)
    return false;
#endif
}

QByteArray SpellChecker::encode(const QString &s) const
{
    // dictionaries name their encoding as ISO8859-1, UTF-8, ...
    QByteArray name = m_encoding.toUpper();
    if (name.startsWith("ISO8859"))
        name.insert(3, '-');
    auto enc = QStringConverter::encodingForName(name.constData());
    if (!enc || *enc == QStringConverter::Utf8)
        return s.toUtf8();
    QStringEncoder e(*enc);
    return e.encode(s);
}

QString SpellChecker::decode(const char *s) const
{
    QByteArray name = m_encoding.toUpper();
    if (name.startsWith("ISO8859"))
        name.insert(3, '-');
    auto enc = QStringConverter::encodingForName(name.constData());
    if (!enc || *enc == QStringConverter::Utf8)
        return QString::fromUtf8(s);
    QStringDecoder d(*enc);
    return d.decode(QByteArray(s));
}

bool SpellChecker::check(const QString &word) const
{
#if QTFUGUE_HUNSPELL
    if (!m_handle || m_ignored.contains(word))
        return true;
    return Hunspell_spell(m_handle, encode(word).constData()) != 0;
#else
    Q_UNUSED(word)
    return true;
#endif
}

QStringList SpellChecker::suggest(const QString &word, int max) const
{
    QStringList out;
#if QTFUGUE_HUNSPELL
    if (!m_handle)
        return out;
    char **list = nullptr;
    const int n = Hunspell_suggest(m_handle, &list, encode(word).constData());
    for (int i = 0; i < n && out.size() < max; ++i)
        out << decode(list[i]);
    Hunspell_free_list(m_handle, &list, n);
#else
    Q_UNUSED(word)
    Q_UNUSED(max)
#endif
    return out;
}

void SpellChecker::addToDictionary(const QString &word)
{
    const QString w = word.trimmed();
    if (w.isEmpty())
        return;
#if QTFUGUE_HUNSPELL
    if (m_handle)
        Hunspell_add(m_handle, encode(w).constData());
#endif
    // keep it: one word a line, UTF-8, sorted
    QStringList all;
    QFile in(personalDictionaryPath());
    if (in.open(QIODevice::ReadOnly | QIODevice::Text))
        all = QString::fromUtf8(in.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    in.close();
    if (!all.contains(w)) {
        all << w;
        all.sort(Qt::CaseInsensitive);
        QDir().mkpath(QFileInfo(personalDictionaryPath()).absolutePath());
        QSaveFile out(personalDictionaryPath());
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) {
            out.write((all.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
            out.commit();
        }
    }
    emit dictionaryChanged();
}

void SpellChecker::ignore(const QString &word)
{
    m_ignored.insert(word);
    emit dictionaryChanged();
}

QList<SpellChecker::Word> SpellChecker::words(const QString &text)
{
    QList<Word> out;
    int lineStart = 0;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        // a tf command isn't prose
        if (!line.trimmed().startsWith(QLatin1Char('/'))) {
            const auto links = Links::find(line);
            QTextBoundaryFinder f(QTextBoundaryFinder::Word, line);
            int start = 0;
            while (f.toNextBoundary() >= 0) {
                const int end = int(f.position());
                QString w = line.mid(start, end - start);
                int s = start;
                // apostrophes and quotes round a word aren't part of it
                while (!w.isEmpty() && (w.front() == QLatin1Char('\'') || w.front() == QChar(0x2019))) {
                    w.remove(0, 1);
                    ++s;
                }
                while (!w.isEmpty() && (w.back() == QLatin1Char('\'') || w.back() == QChar(0x2019)))
                    w.chop(1);
                bool letters = false, digits = false;
                for (const QChar c : std::as_const(w)) {
                    letters = letters || c.isLetter();
                    digits = digits || c.isDigit();
                }
                bool inLink = false;
                for (const auto &l : links)
                    inLink = inLink || (s >= l.start && s < l.start + l.length);
                if (letters && !digits && !inLink)
                    out.append({lineStart + s, int(w.size()), w});
                start = end;
            }
        }
        lineStart += int(line.size()) + 1;
    }
    return out;
}

QList<SpellChecker::Word> SpellChecker::misspelled(const QString &text) const
{
    QList<Word> out;
    if (!isReady())
        return out;
    const auto all = words(text);
    for (const Word &w : all)
        if (!check(w.text))
            out << w;
    return out;
}
