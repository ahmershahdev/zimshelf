// SPDX-License-Identifier: GPL-3.0-or-later
#include "shelfstore.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QSettings>

#include <algorithm>
#include <cmath>

namespace {
QString recordKey(const char *group, const QString &source, const QString &article = {})
{
    const auto identity = source.toUtf8() + '\0' + article.toUtf8();
    const auto hash = QCryptographicHash::hash(identity, QCryptographicHash::Sha256).toHex();
    return QLatin1String(group) + QLatin1Char('/') + QString::fromLatin1(hash);
}

QVariantList records(QSettings &settings, const char *group)
{
    QVariantList result;
    settings.beginGroup(QLatin1String(group));
    for (const auto &key : settings.childKeys()) {
        const auto record = settings.value(key).toMap();
        if (!record.value(QStringLiteral("source")).toString().isEmpty()) {
            result.append(record);
        }
    }
    settings.endGroup();

    std::stable_sort(result.begin(), result.end(), [](const QVariant &left, const QVariant &right) {
        const auto timestamp = QStringLiteral("updated");
        return left.toMap().value(timestamp).toLongLong() > right.toMap().value(timestamp).toLongLong();
    });
    return result;
}
}

ShelfStore::ShelfStore()
{
    QSettings settings;
    sync(settings);
}

void ShelfStore::sync(QSettings &settings)
{
    settings.sync();
    const auto error = settings.status() == QSettings::NoError
        ? QString() : tr("ZimShelf could not access your library and bookmarks.");
    if (m_error != error) {
        m_error = error;
        emit errorChanged();
    }
    if (!m_error.isEmpty()) {
        return;
    }

    const auto archives = records(settings, "library");
    const auto bookmarks = records(settings, "bookmarks");
    if (m_archives != archives || m_bookmarks != bookmarks) {
        m_archives = archives;
        m_bookmarks = bookmarks;
        emit shelfChanged();
    }
}

void ShelfStore::rememberArchive(const QUrl &source, const QString &title)
{
    if (!source.isLocalFile()) {
        return;
    }

    const auto url = source.toString(QUrl::FullyEncoded);
    QSettings settings;
    settings.setValue(recordKey("library", url),
                      QVariantMap{{QStringLiteral("source"), url},
                                  {QStringLiteral("title"), title},
                                  {QStringLiteral("location"), source.toLocalFile()},
                                  {QStringLiteral("updated"), QDateTime::currentMSecsSinceEpoch()}});
    sync(settings);
}

void ShelfStore::removeArchive(const QUrl &source)
{
    if (!source.isLocalFile()) {
        return;
    }

    QSettings settings;
    settings.remove(recordKey("library", source.toString(QUrl::FullyEncoded)));
    sync(settings);
}

void ShelfStore::setBookmark(const QUrl &source, const QString &article, const QString &title,
                             const QString &archiveTitle, bool saved)
{
    if (!source.isLocalFile() || article.isEmpty()) {
        return;
    }

    const auto url = source.toString(QUrl::FullyEncoded);
    const auto key = recordKey("bookmarks", url, article);
    QSettings settings;
    if (saved) {
        settings.setValue(key, QVariantMap{{QStringLiteral("source"), url},
                                           {QStringLiteral("article"), article},
                                           {QStringLiteral("title"), title},
                                           {QStringLiteral("archiveTitle"), archiveTitle},
                                           {QStringLiteral("updated"), QDateTime::currentMSecsSinceEpoch()}});
    } else {
        settings.remove(key);
    }
    sync(settings);
}

QVariantMap ShelfStore::readingPosition(const QUrl &source) const
{
    if (!source.isLocalFile()) {
        return {};
    }

    QSettings settings;
    return settings.value(recordKey("reading", source.toString(QUrl::FullyEncoded))).toMap();
}

void ShelfStore::saveReadingPosition(const QUrl &source, const QString &article, double position)
{
    if (!source.isLocalFile() || article.isEmpty() || !std::isfinite(position)) {
        return;
    }

    QSettings settings;
    settings.setValue(recordKey("reading", source.toString(QUrl::FullyEncoded)),
                      QVariantMap{{QStringLiteral("article"), article},
                                  {QStringLiteral("position"), std::clamp(position, 0.0, 1.0)}});
}
