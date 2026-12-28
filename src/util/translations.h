#pragma once

#include <QCoreApplication>
#include <QDirIterator>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibraryInfo>
#include <QLocale>
#include <QSet>
#include <QString>
#include <QTranslator>
#include <QtDebug>

#include "preferences/usersettings.h"

namespace mixxx {

/// Translates the texts of the MIXXX DJ Pro skins, which are written in
/// Brazilian Portuguese, from a JSON dictionary {"source text": "translation"}
class DictionaryTranslator : public QTranslator {
  public:
    /// Only for the texts of the skins (the names of their QML files are the
    /// contexts), which stay in English in every language of the app
    void limitToSkins(const QString& skinsPath) {
        QDirIterator skins(skinsPath,
                {QStringLiteral("TrackIDJ*")},
                QDir::Dirs | QDir::NoDotAndDotDot);
        while (skins.hasNext()) {
            QDirIterator files(skins.next(),
                    {QStringLiteral("*.qml")},
                    QDir::Files,
                    QDirIterator::Subdirectories);
            while (files.hasNext()) {
                files.next();
                m_contexts.insert(files.fileInfo().completeBaseName());
            }
        }
        // The SMART MIX panel is shared by all the skins
        m_contexts.insert(QStringLiteral("SmartMix"));
        m_skinsOnly = true;
    }

    /// Only for the texts of one context
    void limitToContext(const QString& context) {
        m_contexts.insert(context);
        m_oneContext = true;
    }

    explicit DictionaryTranslator(QObject* pParent)
            : QTranslator(pParent) {
    }

    bool loadDictionary(const QString& filePath) {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) {
            return false;
        }
        const QJsonObject dictionary = QJsonDocument::fromJson(file.readAll()).object();
        for (auto it = dictionary.constBegin(); it != dictionary.constEnd(); ++it) {
            m_texts.insert(it.key(), it.value().toString());
        }
        return !m_texts.isEmpty();
    }

    QString translate(const char* context,
            const char* sourceText,
            const char* disambiguation,
            int n) const override {
        Q_UNUSED(disambiguation);
        Q_UNUSED(n);
        const QString text = QString::fromUtf8(sourceText);
        if (m_skinsOnly) {
            // A text without an entry is written in English already
            return m_contexts.contains(QString::fromUtf8(context))
                    ? m_texts.value(text, text)
                    : QString();
        }
        if (m_oneContext && !m_contexts.contains(QString::fromUtf8(context))) {
            return QString();
        }
        return m_texts.value(text);
    }

    bool isEmpty() const override {
        return m_texts.isEmpty();
    }

  private:
    QHash<QString, QString> m_texts;
    QSet<QString> m_contexts;
    bool m_skinsOnly{false};
    bool m_oneContext{false};
};

class Translations {
  public:
    static void initializeTranslations(UserSettingsPointer pConfig,
            QCoreApplication* pApp,
            const QString& cmdlineLocaleString) {
        const QString translationsPath =
                pConfig->getResourcePath() + QStringLiteral("translations/");

        // Called again when the language is changed while running: drop the
        // translators of the previous language first
        const auto oldTranslators =
                pApp->findChildren<QTranslator*>(Qt::FindDirectChildrenOnly);
        for (QTranslator* pOldTranslator : oldTranslators) {
            pApp->removeTranslator(pOldTranslator);
            delete pOldTranslator;
        }

        // Set the default locale, if specified via command line or config
        // file. If neither is the case, the default locale will be the
        // system's locale.
        QString customLocaleString;
        if (!cmdlineLocaleString.isEmpty()) {
            customLocaleString = cmdlineLocaleString;
        } else {
            customLocaleString = pConfig->getValue(
                    ConfigKey("[Config]", "Locale"), QString());
            // TRACK IDJ opens in English until the user picks another
            // language in the skin menu; that choice is saved and kept
            if (customLocaleString.isEmpty()) {
                customLocaleString = QStringLiteral("en_US");
                pConfig->setValue(ConfigKey("[Config]", "Locale"), customLocaleString);
            }
        }

        if (!customLocaleString.isEmpty()) {
            const QLocale customLocale = QLocale(customLocaleString);
            // If the customLocaleString is not a valid locale, Qt will
            // automatically use the "C" locale instead. In that case,
            // let's print a warning.
            if (customLocaleString.compare(
                        QStringLiteral("C"), Qt::CaseInsensitive) != 0 &&
                    customLocale.language() == QLocale::C) {
                qWarning() << "Custom locale not found, using 'C' locale "
                              "(check your configuration to avoid this "
                              "warning).";
            }
            QLocale::setDefault(customLocale);
        }
#if defined(__APPLE__) && (QT_VERSION < QT_VERSION_CHECK(6, 2, 0))
        else {
            // Workaround https://github.com/mixxxdj/mixxx/issues/11195 and
            // QTBUG-90971 fixed in Qt 6.2
            const auto sysLocale = QLocale::system();
            QLocale::setDefault(QLocale(sysLocale.language(), sysLocale.country()));
        }
#endif

        // Constructs a QLocale object initialized with the default locale. If
        // no default locale was set using setDefault(), this locale will be
        // the same as the one returned by system().
        QLocale locale;

        // Do not try to load translations if we're using 'C' locale.
        if (locale.language() == QLocale::C) {
            qDebug() << "Skipping loading of translations because the 'C' locale is used.";
            return;
        }

        // Texts of the MIXXX DJ Pro skins and the texts missing from the
        // Mixxx translations (also needed for English)
        {
            auto* pSkinTranslator = new DictionaryTranslator(pApp);
            const QString dictionaryPath = translationsPath +
                    QStringLiteral("mixxxdjpro_") +
                    QLocale::languageToCode(locale.language()) +
                    QStringLiteral(".json");
            if (pSkinTranslator->loadDictionary(dictionaryPath)) {
                pApp->installTranslator(pSkinTranslator);
            } else {
                qWarning() << "Failed to load skin translations from" << dictionaryPath;
                delete pSkinTranslator;
            }
        }

        // Don't bother loading a translation if the first ui-langauge is
        // English because the interface is already in English. This fixes
        // the case where the user's install of Qt doesn't have an explicit
        // English translation file and the fact that we don't ship a
        // mixxx_en.qm.
        if (locale.language() == QLocale::English &&
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
                (locale.territory() == QLocale::UnitedStates ||
                        locale.territory() == QLocale::AnyCountry)
#else
                (locale.country() == QLocale::UnitedStates ||
                        locale.country() == QLocale::AnyCountry)
#endif
        ) {
            qDebug() << "Skipping loading of translations because the locale is 'en' or 'en_US'.";
            return;
        }
        // Load Qt translations for this locale from the system translation
        // path. This is the lowest precedence QTranslator.
        bool qtFound = installTranslations(pApp,
                locale,
                QStringLiteral("qt"),
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
                QLibraryInfo::path(QLibraryInfo::TranslationsPath),
#else
                QLibraryInfo::location(QLibraryInfo::TranslationsPath),
#endif
                false);

        if (!qtFound) {
            // Alternative, load Qt translations for this locale from the Mixxx translations
            // folder.
            installTranslations(pApp, locale, QStringLiteral("qt"), translationsPath, true);
        }

        // Load Mixxx specific translations for this locale from the Mixxx
        // translations folder.
        installTranslations(pApp, locale, QStringLiteral("mixxx"), translationsPath, true);

        // The skins are always in English. Installed last, so it is asked first
        auto* pEnglishSkins = new DictionaryTranslator(pApp);
        if (pEnglishSkins->loadDictionary(
                    translationsPath + QStringLiteral("mixxxdjpro_en.json"))) {
            pEnglishSkins->limitToSkins(pConfig->getResourcePath() + QStringLiteral("skins"));
            pApp->installTranslator(pEnglishSkins);
        } else {
            delete pEnglishSkins;
        }

        // The names of the effects and of their knobs are shown on the skins
        // and on the controllers: the same in every language
        auto* pEffectNames = new DictionaryTranslator(pApp);
        if (pEffectNames->loadDictionary(
                    translationsPath + QStringLiteral("mixxxdjpro_effects.json"))) {
            pEffectNames->limitToContext(QStringLiteral("QObject"));
            pApp->installTranslator(pEffectNames);
        } else {
            delete pEffectNames;
        }
    }
    Translations() = delete;

  private:
    static bool installTranslations(QCoreApplication* pApp,
            const QLocale& locale,
            const QString& translation,
            const QString& translationsPath,
            bool warnOnFailure) {
        QTranslator* pTranslator = new QTranslator(pApp);
        const bool success = pTranslator->load(
                locale, translation, QStringLiteral("_"), translationsPath);
        if (!success) {
            if (warnOnFailure) {
                qWarning()
                        << "Failed to load" << translation << "translations for locale"
                        << locale.name()
                        << "from" << translationsPath;
            }
            delete pTranslator;
            return false;
        }

        qDebug() << "Loaded" << translation << "translations for locale"
                 << locale.name()
                 << "from" << pTranslator->filePath();
        pApp->installTranslator(pTranslator);
        return true;
    }
};

}  // namespace mixxx
