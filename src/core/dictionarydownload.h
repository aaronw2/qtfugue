// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

// Gets a Hunspell dictionary from LibreOffice's collection, and puts it in
// the user's dictionaries folder: for Windows and macOS, which have no
// packages of them.  Deleting this stops it, with nothing saved.
class DictionaryDownload : public QObject {
    Q_OBJECT
public:
    explicit DictionaryDownload(QObject *parent = nullptr) : QObject(parent) {}

    static bool offered();	// on this system
    static QStringList languages();	// that can be downloaded, e.g. en_US
    static QString directory();	// where they go
    // another place to get them, for the tests; also makes offered() true
    static void setSource(const QUrl &url);

    void start(const QString &language);
    QString errorString() const { return m_error; }	// empty: it worked

signals:
    void finished();

private:
    void get(const QString &suffix);
    void save();
    void finish(const QString &error);

    QNetworkAccessManager m_network;
    QString m_language;
    QByteArray m_aff, m_dic;
    QString m_error;
};
