#pragma once

#include <QSqlDatabase>
#include <QtDebug>

#include "util/string.h"

namespace mixxx {

class DbConnection final {
  public:
    // Order string fields lexicographically with a
    // custom collation function if available (SQLite3).
    // Otherwise the query is returned unmodified.
    static QString collateLexicographically(
            const QString& orderByQuery);

    static int likeCompareLatinLow(
        QString* pattern,
        QString* string,
        QChar esc);

    static void makeStringLatinLow(QString* string);

    /// Typo tolerant search: true when a word of the text (or the start of a
    /// longer word, or two words written together) is the search term with
    /// a typing error (1 letter wrong, missing, extra or swapped; 2 for terms
    /// of 8 letters or more). Only for terms of 5 letters or more, with the
    /// same first letter, so it finds "madona" -> "Madonna" without noise.
    /// The term must already be made latin low (makeStringLatinLow).
    static bool fuzzyContainsLatinLow(const QString& text, const QString& term);

    struct Params {
        QString type;
        QString connectOptions;
        QString hostName;
        QString filePath;
        QString userName;
        QString password;
    };

    // All constructors are reserved for DbConnectionPool!!
    DbConnection(
            const Params& params,
            const QString& connectionName);
    DbConnection(
            const DbConnection& prototype,
            const QString& connectionName);
    ~DbConnection();

    QString name() const {
        return m_sqlDatabase.connectionName();
    }

    bool open();
    void close();

    bool isOpen() const {
        return m_sqlDatabase.isOpen();
    }

    operator QSqlDatabase() const {
        return m_sqlDatabase;
    }

    friend QDebug operator<<(QDebug debug, const DbConnection& connection);

  private:
    DbConnection(const DbConnection&) = delete;
    DbConnection(const DbConnection&&) = delete;

    QSqlDatabase m_sqlDatabase;
    mixxx::StringCollator m_collator;
};

} // namespace mixxx
