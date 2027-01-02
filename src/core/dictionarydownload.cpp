// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dictionarydownload.h"

#include <QDir>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>

// One commit of the collection, so that the files stay where the table says.
static const char collection[] =
    "https://raw.githubusercontent.com/LibreOffice/dictionaries/"
    "79195b017e6d70151337856c59e7d13d311d6630/";

static const struct {
    const char *language;
    const char *path;	// in the collection, without .aff or .dic
} dictionaries[] = {
    {"af_ZA", "af_ZA/af_ZA"},
    {"an_ES", "an_ES/an_ES"},
    {"ar", "ar/ar"},
    {"as_IN", "as_IN/as_IN"},
    {"be_BY", "be_BY/be-official"},
    {"bg_BG", "bg_BG/bg_BG"},
    {"bn_BD", "bn_BD/bn_BD"},
    {"bo", "bo/bo"},
    {"br_FR", "br_FR/br_FR"},
    {"bs_BA", "bs_BA/bs_BA"},
    {"ca", "ca/dictionaries/ca"},
    {"ca-valencia", "ca/dictionaries/ca-valencia"},
    {"ckb", "ckb/dictionaries/ckb"},
    {"cs_CZ", "cs_CZ/cs_CZ"},
    {"da_DK", "da_DK/da_DK"},
    {"de_AT", "de/de_AT_frami"},
    {"de_CH", "de/de_CH_frami"},
    {"de_DE", "de/de_DE_frami"},
    {"el_GR", "el_GR/el_GR"},
    {"en_AU", "en/en_AU"},
    {"en_CA", "en/en_CA"},
    {"en_GB", "en/en_GB"},
    {"en_US", "en/en_US"},
    {"en_ZA", "en/en_ZA"},
    {"eo", "eo/eo"},
    {"es_AR", "es/es_AR"},
    {"es_BO", "es/es_BO"},
    {"es_CL", "es/es_CL"},
    {"es_CO", "es/es_CO"},
    {"es_CR", "es/es_CR"},
    {"es_CU", "es/es_CU"},
    {"es_DO", "es/es_DO"},
    {"es_EC", "es/es_EC"},
    {"es_ES", "es/es_ES"},
    {"es_GQ", "es/es_GQ"},
    {"es_GT", "es/es_GT"},
    {"es_HN", "es/es_HN"},
    {"es_MX", "es/es_MX"},
    {"es_NI", "es/es_NI"},
    {"es_PA", "es/es_PA"},
    {"es_PE", "es/es_PE"},
    {"es_PH", "es/es_PH"},
    {"es_PR", "es/es_PR"},
    {"es_PY", "es/es_PY"},
    {"es_SV", "es/es_SV"},
    {"es_US", "es/es_US"},
    {"es_UY", "es/es_UY"},
    {"es_VE", "es/es_VE"},
    {"et_EE", "et_EE/et_EE"},
    {"fa_IR", "fa_IR/fa-IR"},
    {"fr", "fr_FR/dictionaries/fr"},
    {"gd_GB", "gd_GB/gd_GB"},
    {"gl_ES", "gl/gl_ES"},
    {"gu_IN", "gu_IN/gu_IN"},
    {"gug", "gug/gug"},
    {"he_IL", "he_IL/he_IL"},
    {"hi_IN", "hi_IN/hi_IN"},
    {"hr_HR", "hr_HR/hr_HR"},
    {"hu_HU", "hu_HU/hu_HU"},
    {"id_ID", "id/id_ID"},
    {"is", "is/is"},
    {"it_IT", "it_IT/it_IT"},
    {"kmr_Latn", "kmr_Latn/kmr_Latn"},
    {"kn_IN", "kn_IN/kn_IN"},
    {"ko_KR", "ko_KR/ko_KR"},
    {"lij_IT", "lij_IT/lij_IT"},
    {"lo_LA", "lo_LA/lo_LA"},
    {"lt", "lt_LT/lt"},
    {"lv_LV", "lv_LV/lv_LV"},
    {"mn_MN", "mn_MN/mn_MN"},
    {"mr_IN", "mr_IN/mr_IN"},
    {"nb_NO", "no/nb_NO"},
    {"ne_NP", "ne_NP/ne_NP"},
    {"nl_NL", "nl_NL/nl_NL"},
    {"nn_NO", "no/nn_NO"},
    {"oc_FR", "oc_FR/oc_FR"},
    {"or_IN", "or_IN/or_IN"},
    {"pa_IN", "pa_IN/pa_IN"},
    {"pl_PL", "pl_PL/pl_PL"},
    {"pt_BR", "pt_BR/pt_BR"},
    {"pt_PT", "pt_PT/pt_PT"},
    {"ro_RO", "ro/ro_RO"},
    {"ru_RU", "ru_RU/ru_RU"},
    {"sa_IN", "sa_IN/sa_IN"},
    {"si_LK", "si_LK/si_LK"},
    {"sk_SK", "sk_SK/sk_SK"},
    {"sl_SI", "sl_SI/sl_SI"},
    {"sq_AL", "sq_AL/sq_AL"},
    {"sr", "sr/sr"},
    {"sr-Latn", "sr/sr-Latn"},
    {"sv_FI", "sv_SE/dictionaries/sv_FI"},
    {"sv_SE", "sv_SE/dictionaries/sv_SE"},
    {"sw_TZ", "sw_TZ/sw_TZ"},
    {"ta_IN", "ta_IN/ta_IN"},
    {"te_IN", "te_IN/te_IN"},
    {"th_TH", "th_TH/th_TH"},
    {"tr_TR", "tr_TR/tr_TR"},
    {"uk_UA", "uk_UA/uk_UA"},
    {"vi_VN", "vi/vi_VN"},
};

static QUrl &source()
{
    static QUrl url;
    return url;
}

void DictionaryDownload::setSource(const QUrl &url)
{
    source() = url;
}

bool DictionaryDownload::offered()
{
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return true;
#else	// the system's packages have them
    return !source().isEmpty();
#endif
}

QStringList DictionaryDownload::languages()
{
    QStringList out;
    for (const auto &d : dictionaries)
        out << QLatin1String(d.language);
    return out;
}

QString DictionaryDownload::directory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/dictionaries");
}

void DictionaryDownload::start(const QString &language)
{
    m_language = language;
    m_error.clear();
    get(QStringLiteral(".aff"));
}

void DictionaryDownload::get(const QString &suffix)
{
    QString path;
    for (const auto &d : dictionaries)
        if (m_language == QLatin1String(d.language))
            path = QLatin1String(d.path) + suffix;
    const QUrl base = source().isEmpty() ? QUrl(QLatin1String(collection)) : source();
    QNetworkRequest request(base.resolved(QUrl(path)));
    request.setTransferTimeout(30000);	// this long without any data
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, suffix] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            finish(reply->errorString());
            return;
        }
        const QByteArray data = reply->readAll();
        if (data.isEmpty()) {
            finish(tr("The server sent an empty file."));
        } else if (suffix == QLatin1String(".aff")) {
            m_aff = data;
            get(QStringLiteral(".dic"));
        } else {
            m_dic = data;
            save();
        }
    });
}

void DictionaryDownload::save()
{
    QDir().mkpath(directory());
    const QString base = directory() + QLatin1Char('/') + m_language;
    QSaveFile aff(base + QStringLiteral(".aff")), dic(base + QStringLiteral(".dic"));
    // both written before either takes its place
    auto write = [](QSaveFile &file, const QByteArray &data) {
        return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.flush();
    };
    const bool affWritten = write(aff, m_aff);
    if (!affWritten || !write(dic, m_dic)) {
        const QSaveFile &file = affWritten ? dic : aff;
        finish(tr("Couldn't write %1: %2").arg(QDir::toNativeSeparators(file.fileName()), file.errorString()));
        return;
    }
    for (QSaveFile *file : {&aff, &dic}) {
        if (!file->commit()) {
            finish(tr("Couldn't write %1: %2").arg(QDir::toNativeSeparators(file->fileName()), file->errorString()));
            return;
        }
    }
    finish(QString());
}

void DictionaryDownload::finish(const QString &error)
{
    m_error = error;
    emit finished();
}
