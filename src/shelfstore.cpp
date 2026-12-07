// SPDX-License-Identifier: GPL-3.0-or-later
#include "shelfstore.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QLocale>
#include <QRegularExpression>
#include <QSettings>
#include <QUuid>
#include <QtConcurrentRun>

#include <zim/archive.h>

#include <algorithm>
#include <cmath>
#include <utility>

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

struct ArchiveInspection {
    QVariantList details;
    QVariantList languages;
    qint64 bytes = 0;
};

ArchiveInspection inspectArchives(const QVariantList &archives)
{
    ArchiveInspection inspection;
    QHash<QString, QString> languages;
    const QRegularExpression languageSeparator(QStringLiteral("[,;\\s]+"));
    for (const auto &record : archives) {
        auto details = record.toMap();
        const QFileInfo file(details.value(QStringLiteral("source")).toUrl().toLocalFile());
        QString status = QStringLiteral("missing");
        QStringList codes;
        QStringList names;
        qint64 bytes = 0;
        if (file.exists()) {
            bytes = file.isFile() ? file.size() : 0;
            status = QStringLiteral("unreadable");
            if (file.isFile() && file.isReadable()) {
                try {
                    const zim::Archive archive(file.absoluteFilePath().toStdString());
                    status = QStringLiteral("ready");
                    try {
                        const auto metadata = QString::fromStdString(archive.getMetadata("Language")).toLower();
                        for (auto code : metadata.split(languageSeparator, Qt::SkipEmptyParts)) {
                            const auto language = QLocale::codeToLanguage(code.section(QLatin1Char('-'), 0, 0));
                            auto name = code;
                            if (language != QLocale::AnyLanguage && language != QLocale::C) {
                                code = QLocale::languageToCode(language);
                                name = QLocale::languageToString(language);
                            } else if (code == QLatin1String("mul")) {
                                name = ShelfStore::tr("Multiple languages");
                            }
                            if (!codes.contains(code)) {
                                codes.append(code);
                                names.append(name);
                                languages.insert(code, name);
                            }
                        }
                    } catch (const std::exception &) {
                    }
                } catch (const std::exception &) {
                    status = QStringLiteral("invalid");
                }
            }
        }
        details.insert(QStringLiteral("status"), status);
        details.insert(QStringLiteral("bytes"), bytes);
        details.insert(QStringLiteral("sizeLabel"), QLocale().formattedDataSize(bytes));
        details.insert(QStringLiteral("languageCodes"), codes);
        details.insert(QStringLiteral("languageLabel"), names.join(QStringLiteral(", ")));
        inspection.bytes += bytes;
        inspection.details.append(details);
    }
    for (auto it = languages.cbegin(); it != languages.cend(); ++it) {
        inspection.languages.append(QVariantMap{{QStringLiteral("code"), it.key()}, {QStringLiteral("name"), it.value()}});
    }
    std::sort(inspection.languages.begin(), inspection.languages.end(), [](const QVariant &left, const QVariant &right) {
        const auto name = QStringLiteral("name");
        return QString::localeAwareCompare(left.toMap().value(name).toString(), right.toMap().value(name).toString()) < 0;
    });
    return inspection;
}
}

ShelfStore::ShelfStore()
{
    QSettings settings;
    settings.beginGroup(QStringLiteral("reader"));
    m_readerFontSize = std::clamp(settings.value(QStringLiteral("fontSize"), m_readerFontSize).toInt(), 14, 28);
    m_readerLineSpacing = std::clamp(settings.value(QStringLiteral("lineSpacing"), m_readerLineSpacing).toInt(), 130, 210);
    m_darkReader = settings.value(QStringLiteral("dark"), m_darkReader).toBool();
    settings.endGroup();
    m_collections = settings.value(QStringLiteral("guideCollections")).toList();
    sync(settings);
    syncHighlights(settings);
}

void ShelfStore::updateError(const QSettings &settings)
{
    const auto error = settings.status() == QSettings::NoError
        ? QString() : tr("ZimShelf could not save or read your library data.");
    if (m_error != error) {
        m_error = error;
        emit errorChanged();
    }
}

void ShelfStore::sync(QSettings &settings)
{
    settings.sync();
    updateError(settings);
    if (!m_error.isEmpty()) {
        return;
    }

    const auto archives = records(settings, "library");
    const auto bookmarks = records(settings, "bookmarks");
    if (m_archives != archives || m_bookmarks != bookmarks) {
        const bool archiveListChanged = archives != m_archives;
        m_archives = archives;
        m_bookmarks = bookmarks;
        emit shelfChanged();
        if (archiveListChanged && (m_checkingArchives || !m_inspectedArchives.isEmpty())) {
            refreshArchiveDetails();
        }
    }
}

void ShelfStore::refreshArchiveDetails(bool force)
{
    if (m_checkingArchives) {
        m_refreshRequested = m_refreshRequested || force || m_inspectedArchives != m_archives;
        return;
    }
    if (!force && m_inspectedArchives == m_archives) {
        return;
    }

    m_inspectedArchives = m_archives;
    m_checkingArchives = true;
    emit archiveDetailsChanged();

    auto *watcher = new QFutureWatcher<ArchiveInspection>(this);
    connect(watcher, &QFutureWatcher<ArchiveInspection>::finished, this, [this, watcher] {
        const auto result = watcher->result();
        watcher->deleteLater();
        if (m_inspectedArchives == m_archives) {
            m_archiveDetails = result.details;
            m_archiveLanguages = result.languages;
            m_archiveSize = QLocale().formattedDataSize(result.bytes);
        }
        m_checkingArchives = false;
        const bool refreshAgain = std::exchange(m_refreshRequested, false);
        if (refreshAgain) {
            refreshArchiveDetails(true);
        } else {
            emit archiveDetailsChanged();
        }
    });
    watcher->setFuture(QtConcurrent::run(inspectArchives, m_inspectedArchives));
}

int ShelfStore::collectionIndex(const QString &id) const
{
    for (int index = 0; index < m_collections.size(); ++index) {
        if (m_collections.at(index).toMap().value(QStringLiteral("id")).toString() == id) {
            return index;
        }
    }
    return -1;
}

bool ShelfStore::saveCollections(const QVariantList &collections)
{
    if (collections == m_collections) {
        return true;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("guideCollections"), collections);
    settings.sync();
    updateError(settings);
    if (settings.status() != QSettings::NoError) {
        return false;
    }
    m_collections = collections;
    emit collectionsChanged();
    return true;
}

QString ShelfStore::createCollection(const QString &name)
{
    const auto title = name.trimmed().left(120);
    if (title.isEmpty()) {
        return {};
    }
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    auto collections = m_collections;
    collections.append(QVariantMap{{QStringLiteral("id"), id},
                                   {QStringLiteral("name"), title},
                                   {QStringLiteral("items"), QVariantList{}}});
    return saveCollections(collections) ? id : QString();
}

void ShelfStore::renameCollection(const QString &id, const QString &name)
{
    const auto index = collectionIndex(id);
    const auto title = name.trimmed().left(120);
    if (index < 0 || title.isEmpty()) {
        return;
    }
    auto collections = m_collections;
    auto collection = collections.at(index).toMap();
    collection.insert(QStringLiteral("name"), title);
    collections[index] = collection;
    saveCollections(collections);
}

void ShelfStore::removeCollection(const QString &id)
{
    const auto index = collectionIndex(id);
    if (index < 0) {
        return;
    }
    auto collections = m_collections;
    collections.removeAt(index);
    saveCollections(collections);
}

void ShelfStore::updateCollectionItems(int index, const QVariantList &items)
{
    auto collections = m_collections;
    auto collection = collections.at(index).toMap();
    collection.insert(QStringLiteral("items"), items);
    collections[index] = collection;
    saveCollections(collections);
}

void ShelfStore::addToCollection(const QString &id, const QUrl &source, const QString &article,
                                const QString &title, const QString &archiveTitle)
{
    const auto index = collectionIndex(id);
    if (index < 0 || !source.isLocalFile() || article.isEmpty()) {
        return;
    }
    auto items = m_collections.at(index).toMap().value(QStringLiteral("items")).toList();
    const auto url = source.toString(QUrl::FullyEncoded);
    const auto duplicate = std::any_of(items.cbegin(), items.cend(), [&](const QVariant &entry) {
        const auto item = entry.toMap();
        return item.value(QStringLiteral("source")).toString() == url
            && item.value(QStringLiteral("article")).toString() == article;
    });
    if (duplicate) {
        return;
    }
    items.append(QVariantMap{{QStringLiteral("source"), url},
                             {QStringLiteral("article"), article},
                             {QStringLiteral("title"), title},
                             {QStringLiteral("archiveTitle"), archiveTitle},
                             {QStringLiteral("note"), QString()}});
    updateCollectionItems(index, items);
}

void ShelfStore::editCollectionItem(const QString &id, int index, const QString &note)
{
    const auto collection = collectionIndex(id);
    if (collection < 0) {
        return;
    }
    auto items = m_collections.at(collection).toMap().value(QStringLiteral("items")).toList();
    if (index < 0 || index >= items.size()) {
        return;
    }
    auto item = items.at(index).toMap();
    item.insert(QStringLiteral("note"), note.trimmed().left(4000));
    items[index] = item;
    updateCollectionItems(collection, items);
}

void ShelfStore::moveCollectionItem(const QString &id, int index, int direction)
{
    const auto collection = collectionIndex(id);
    if (collection < 0 || (direction != -1 && direction != 1)) {
        return;
    }
    auto items = m_collections.at(collection).toMap().value(QStringLiteral("items")).toList();
    if (index < 0 || index >= items.size() || index + direction < 0 || index + direction >= items.size()) {
        return;
    }
    items.move(index, index + direction);
    updateCollectionItems(collection, items);
}

void ShelfStore::removeCollectionItem(const QString &id, int index)
{
    const auto collection = collectionIndex(id);
    if (collection < 0) {
        return;
    }
    auto items = m_collections.at(collection).toMap().value(QStringLiteral("items")).toList();
    if (index < 0 || index >= items.size()) {
        return;
    }
    items.removeAt(index);
    updateCollectionItems(collection, items);
}

void ShelfStore::rememberArchive(const QUrl &source, const QString &title)
{
    if (!source.isLocalFile()) {
        return;
    }

    const auto url = source.toString(QUrl::FullyEncoded);
    QSettings settings;
    const auto previous = settings.value(recordKey("library", url)).toMap();
    if (!m_archives.isEmpty() && m_archives.first().toMap().value(QStringLiteral("source")).toString() == url
        && previous.value(QStringLiteral("title")).toString() == title) {
        return;
    }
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
                             const QString &archiveTitle, bool saved, double position)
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
                                           {QStringLiteral("position"), std::isfinite(position) ? std::clamp(position, 0.0, 1.0) : 0.0},
                                           {QStringLiteral("updated"), QDateTime::currentMSecsSinceEpoch()}});
    } else {
        settings.remove(key);
    }
    sync(settings);
}

void ShelfStore::syncHighlights(QSettings &settings)
{
    settings.sync();
    updateError(settings);
    if (settings.status() != QSettings::NoError) {
        return;
    }
    const auto highlights = records(settings, "highlights");
    if (m_highlights != highlights) {
        m_highlights = highlights;
        emit highlightsChanged();
    }
}

void ShelfStore::addHighlight(const QUrl &source, const QString &article, const QString &title,
                              const QString &archiveTitle, const QVariantMap &anchor)
{
    const auto quote = anchor.value(QStringLiteral("quote")).toString();
    const auto start = anchor.value(QStringLiteral("start"), -1).toInt();
    if (!source.isLocalFile() || article.isEmpty() || start < 0 || quote.trimmed().isEmpty() || quote.size() > 4000) {
        return;
    }
    const auto url = source.toString(QUrl::FullyEncoded);
    const auto id = recordKey("highlights", url, article + QChar::Null + QString::number(start)
                              + QChar::Null + quote).section(QLatin1Char('/'), -1);
    QSettings settings;
    settings.setValue(QStringLiteral("highlights/") + id,
                      QVariantMap{{QStringLiteral("id"), id},
                                  {QStringLiteral("source"), url},
                                  {QStringLiteral("article"), article},
                                  {QStringLiteral("title"), title},
                                  {QStringLiteral("archiveTitle"), archiveTitle},
                                  {QStringLiteral("quote"), quote},
                                  {QStringLiteral("start"), start},
                                  {QStringLiteral("prefix"), anchor.value(QStringLiteral("prefix")).toString().right(48)},
                                  {QStringLiteral("suffix"), anchor.value(QStringLiteral("suffix")).toString().left(48)},
                                  {QStringLiteral("updated"), QDateTime::currentMSecsSinceEpoch()}});
    syncHighlights(settings);
}

void ShelfStore::removeHighlight(const QUrl &source, const QString &id)
{
    const auto url = source.toString(QUrl::FullyEncoded);
    const auto match = std::any_of(m_highlights.cbegin(), m_highlights.cend(), [&](const QVariant &entry) {
        const auto item = entry.toMap();
        return item.value(QStringLiteral("id")).toString() == id
            && item.value(QStringLiteral("source")).toString() == url;
    });
    if (!match) {
        return;
    }
    QSettings settings;
    settings.remove(QStringLiteral("highlights/") + id);
    syncHighlights(settings);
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

void ShelfStore::setReaderPreferences(int fontSize, int lineSpacing, bool dark)
{
    fontSize = std::clamp(fontSize, 14, 28);
    lineSpacing = std::clamp(lineSpacing, 130, 210);
    if (fontSize == m_readerFontSize && lineSpacing == m_readerLineSpacing && dark == m_darkReader) {
        return;
    }

    m_readerFontSize = fontSize;
    m_readerLineSpacing = lineSpacing;
    m_darkReader = dark;
    QSettings settings;
    settings.beginGroup(QStringLiteral("reader"));
    settings.setValue(QStringLiteral("fontSize"), fontSize);
    settings.setValue(QStringLiteral("lineSpacing"), lineSpacing);
    settings.setValue(QStringLiteral("dark"), dark);
    emit readerPreferencesChanged();
}
