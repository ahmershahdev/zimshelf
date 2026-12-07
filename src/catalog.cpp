// SPDX-License-Identifier: GPL-3.0-or-later
#include "catalog.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QUrlQuery>
#include <QXmlStreamReader>

#include <zim/archive.h>

#include <algorithm>
#include <utility>

namespace {
constexpr int pageSize = 24;
constexpr qsizetype maxFeedSize = 2 * 1024 * 1024;
constexpr auto atom = "http://www.w3.org/2005/Atom";
constexpr auto opensearch = "http://a9.com/-/spec/opensearch/1.1/";

bool isHttps(const QUrl &url)
{
    return url.isValid() && url.scheme() == QLatin1String("https") && !url.host().isEmpty()
        && url.userInfo().isEmpty();
}

bool isZim(const QString &path)
{
    try {
        const zim::Archive archive(path.toStdString());
        return true;
    } catch (const std::exception &) {
        return false;
    }
}

QString downloadId(const QUrl &url)
{
    return QString::fromLatin1(QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha256).toHex());
}

QString transferKey(const QUrl &url)
{
    return QStringLiteral("downloads/") + downloadId(url);
}

QString archiveFolder()
{
    const auto data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return data.isEmpty() ? QString() : QDir(data).filePath(QStringLiteral("archives"));
}

QString partialPath(const QUrl &url)
{
    return QDir(archiveFolder()).filePath(QStringLiteral(".download-%1.part").arg(downloadId(url)));
}

QByteArray responseValidator(const QNetworkReply &reply)
{
    const auto etag = reply.rawHeader("ETag").trimmed();
    if (etag.size() >= 2 && etag.startsWith('"') && etag.endsWith('"')) {
        return etag;
    }

    const auto lastModified = reply.header(QNetworkRequest::LastModifiedHeader).toDateTime();
    const auto date = QDateTime::fromString(QString::fromLatin1(reply.rawHeader("Date")), Qt::RFC2822Date);
    return lastModified.isValid() && date.isValid() && lastModified.secsTo(date) >= 60
        ? reply.rawHeader("Last-Modified").trimmed() : QByteArray();
}

QNetworkRequest requestFor(const QUrl &url)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("ZimShelf/%1").arg(QCoreApplication::applicationVersion()));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setMaximumRedirectsAllowed(8);
    request.setTransferTimeout(30000);
    return request;
}

QVariantMap readEntry(QXmlStreamReader &xml, const QUrl &feed)
{
    QString title, summary, language, date;
    QUrl downloadUrl;
    qint64 size = 0;
    while (xml.readNextStartElement()) {
        const auto name = xml.name();
        if (name == QLatin1String("title")) {
            title = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
        } else if (name == QLatin1String("summary")) {
            summary = xml.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
        } else if (name == QLatin1String("language")) {
            language = xml.readElementText().trimmed();
        } else if (name == QLatin1String("updated")) {
            date = xml.readElementText().left(10);
        } else if (name == QLatin1String("link")) {
            const auto attrs = xml.attributes();
            const auto type = attrs.value(QLatin1String("type"));
            const auto rel = attrs.value(QLatin1String("rel"));
            const auto candidate = feed.resolved(QUrl(attrs.value(QLatin1String("href")).toString()));
            if (type == QLatin1String("application/x-zim")
                && rel.startsWith(QLatin1String("http://opds-spec.org/acquisition")) && isHttps(candidate)
                && candidate.fileName().endsWith(QLatin1String(".zim"), Qt::CaseInsensitive)) {
                downloadUrl = candidate;
                size = std::max<qint64>(0, attrs.value(QLatin1String("length")).toLongLong());
            }
            xml.skipCurrentElement();
        } else {
            xml.skipCurrentElement();
        }
    }

    if (title.isEmpty() || downloadUrl.isEmpty()) {
        return {};
    }
    return {{QStringLiteral("title"), title}, {QStringLiteral("summary"), summary},
            {QStringLiteral("language"), language}, {QStringLiteral("date"), date},
            {QStringLiteral("url"), downloadUrl}, {QStringLiteral("size"), size},
            {QStringLiteral("sizeLabel"), size > 0 ? QLocale().formattedDataSize(size) : QString()}};
}
}

Catalog::Catalog(const QUrl &feed)
    : m_feed(feed)
{
    reloadPausedDownloads();
}

void Catalog::search(const QString &query)
{
    const auto term = query.trimmed().left(300);
    if (m_feedReply && m_offset == 0 && m_query == term) {
        return;
    }
    if (auto *previous = std::exchange(m_feedReply, nullptr)) {
        previous->abort();
    }
    m_query = term;
    m_offset = 0;
    m_hasMore = false;
    m_entries.clear();
    fetchPage();
}

void Catalog::loadMore()
{
    if (!loading() && m_hasMore) {
        fetchPage();
    }
}

void Catalog::fetchPage()
{
    auto url = m_feed;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("start"), QString::number(m_offset));
    query.addQueryItem(QStringLiteral("count"), QString::number(pageSize));
    if (!m_query.isEmpty()) {
        query.addQueryItem(QStringLiteral("q"), QString::fromLatin1(QUrl::toPercentEncoding(m_query)));
    }
    url.setQuery(query);
    auto request = requestFor(url);
    request.setRawHeader("Accept", "application/atom+xml");
    m_catalogError.clear();
    m_feedData.clear();
    auto *reply = m_network.get(request);
    m_feedReply = reply;
    connect(reply, &QIODevice::readyRead, this, [this, reply] {
        if (reply != m_feedReply) {
            return;
        }
        if (reply->bytesAvailable() > maxFeedSize - m_feedData.size()) {
            m_catalogError = tr("The Kiwix catalogue reply was too large.");
            reply->abort();
            return;
        }
        m_feedData += reply->readAll();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply != m_feedReply) {
            return;
        }
        m_feedReply = nullptr;
        if (reply->error() != QNetworkReply::NoError) {
            if (m_catalogError.isEmpty()) {
                m_catalogError = tr("Could not load the Kiwix catalogue. %1").arg(reply->errorString());
            }
            emit catalogChanged();
            return;
        }

        QXmlStreamReader xml(m_feedData);
        QVariantList page;
        int count = 0;
        int total = -1;
        if (xml.readNextStartElement() && xml.name() == QLatin1String("feed")
            && xml.namespaceUri() == QLatin1String(atom)) {
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("entry") && xml.namespaceUri() == QLatin1String(atom)) {
                    ++count;
                    const auto entry = readEntry(xml, reply->url());
                    if (!entry.isEmpty()) {
                        page.append(entry);
                    }
                } else if (xml.name() == QLatin1String("totalResults")
                           && xml.namespaceUri() == QLatin1String(opensearch)) {
                    bool ok = false;
                    const int value = xml.readElementText().toInt(&ok);
                    if (ok && value >= 0) {
                        total = value;
                    }
                } else {
                    xml.skipCurrentElement();
                }
            }
            while (!xml.atEnd()) {
                xml.readNext();
            }
        } else {
            xml.raiseError(QStringLiteral("Expected an Atom feed"));
        }
        if (xml.hasError()) {
            m_catalogError = tr("The Kiwix catalogue returned an unreadable feed.");
        } else {
            m_entries.append(page);
            m_offset += count;
            m_hasMore = count > 0 && (total >= 0 ? m_offset < total : count == pageSize);
        }
        emit catalogChanged();
    });
    emit catalogChanged();
}

void Catalog::reloadPausedDownloads()
{
    QVariantList downloads;
    QSettings settings;
    settings.beginGroup(QStringLiteral("downloads"));
    for (const auto &key : settings.childKeys()) {
        auto entry = settings.value(key).toMap();
        const auto url = entry.value(QStringLiteral("url")).toUrl();
        if (!isHttps(url) || downloadId(url) != key || url == m_downloadUrl) {
            continue;
        }
        const auto size = QFileInfo(partialPath(url)).size();
        if (size > 0 && !entry.value(QStringLiteral("validator")).toByteArray().isEmpty()) {
            entry.insert(QStringLiteral("progressLabel"), QLocale().formattedDataSize(size));
            downloads.append(entry);
        }
    }
    if (m_pausedDownloads != downloads) {
        m_pausedDownloads = downloads;
        emit pausedDownloadsChanged();
    }
}

double Catalog::progress() const
{
    return m_expectedSize > 0 ? std::min(1.0, double(m_received) / double(m_expectedSize)) : -1.0;
}

QString Catalog::transferProgress() const
{
    const QLocale locale;
    const auto received = locale.formattedDataSize(m_received);
    return m_expectedSize > 0 ? tr("%1 of %2").arg(received, locale.formattedDataSize(m_expectedSize))
                              : tr("%1 downloaded").arg(received);
}

QVariantMap Catalog::storageDetails() const
{
    const QLocale locale;
    const auto folder = archiveFolder();
    if (folder.isEmpty()) {
        return {};
    }
    const QDir downloads(folder);
    qint64 bytes = 0;
    const auto files = downloads.entryInfoList({QStringLiteral("*.zim"), QStringLiteral(".download-*.part")},
                                               QDir::Files | QDir::Hidden | QDir::NoSymLinks);
    for (const auto &file : files) {
        bytes += file.size();
    }
    QDir existing = downloads;
    while (!existing.exists() && !existing.isRoot()) {
        existing = QDir(QFileInfo(existing.absolutePath()).absolutePath());
    }
    const QStorageInfo storage(existing.absolutePath());
    const auto available = storage.bytesAvailable();
    return {{QStringLiteral("downloadBytes"), locale.formattedDataSize(bytes)},
            {QStringLiteral("availableBytes"), available >= 0 ? locale.formattedDataSize(available) : QString()},
            {QStringLiteral("folder"), downloads.exists() ? QUrl::fromLocalFile(folder) : QUrl()}};
}

void Catalog::download(const QUrl &url)
{
    if (downloading()) {
        return;
    }
    const auto matchesUrl = [&url](const QVariant &entry) {
        return entry.toMap().value(QStringLiteral("url")).toUrl() == url;
    };
    const auto selected = std::find_if(m_entries.cbegin(), m_entries.cend(), matchesUrl);
    const auto paused = std::find_if(m_pausedDownloads.cbegin(), m_pausedDownloads.cend(), matchesUrl);
    const auto fileName = url.fileName();
    if ((selected == m_entries.cend() && paused == m_pausedDownloads.cend())
        || !isHttps(url) || fileName.contains(QLatin1Char('/'))
        || fileName.contains(QLatin1Char('\\')) || !fileName.endsWith(QLatin1String(".zim"), Qt::CaseInsensitive)) {
        return;
    }

    const auto entry = (selected != m_entries.cend() ? selected : paused)->toMap();
    m_savedArchive.clear();
    m_downloadError.clear();
    m_downloadTitle = entry.value(QStringLiteral("title")).toString();
    m_cancelled = false;
    m_received = 0;
    m_progressUpdate.invalidate();
    m_expectedSize = entry.value(QStringLiteral("size")).toLongLong();

    const auto folder = archiveFolder();
    m_destination = QDir(folder).filePath(fileName);
    if (folder.isEmpty() || !QDir().mkpath(folder)) {
        m_downloadError = tr("Could not create the archive download folder.");
    } else if (QFileInfo::exists(m_destination)) {
        const QFileInfo existing(m_destination);
        if (existing.isFile() && (m_expectedSize == 0 || existing.size() == m_expectedSize) && isZim(m_destination)) {
            m_savedArchive = QUrl::fromLocalFile(m_destination);
            emit archiveSaved(m_savedArchive, m_downloadTitle);
        } else {
            m_downloadError = tr("A different file already exists at %1.").arg(m_destination);
        }
    } else {
        const auto part = partialPath(url);
        m_downloadLock = std::make_unique<QLockFile>(part + QStringLiteral(".lock"));
        m_downloadLock->setStaleLockTime(0);
        if (!m_downloadLock->tryLock()) {
            m_downloadError = tr("This archive is being downloaded in another ZimShelf window.");
            m_downloadLock.reset();
            emit downloadChanged();
            return;
        }

        m_file.setFileName(part);
        if (m_file.open(QIODevice::ReadWrite)) {
            QSettings settings;
            const auto saved = settings.value(transferKey(url)).toMap();
            const auto savedSize = saved.value(QStringLiteral("size")).toLongLong();
            m_validator = saved.value(QStringLiteral("validator")).toByteArray();
            const auto offset = m_file.size();
            m_resumeOffset = !m_validator.isEmpty() && offset > 0 && (savedSize == 0 || offset < savedSize)
                && (m_expectedSize == 0 || savedSize == 0 || m_expectedSize == savedSize) ? offset : 0;
            if (m_resumeOffset > 0 && m_expectedSize == 0) {
                m_expectedSize = savedSize;
            }
            m_received = m_resumeOffset;
            m_responseEnd = -1;
            m_responseAccepted = false;
            m_discardPartial = false;
            m_downloadUrl = url;
            auto request = requestFor(url);
            request.setRawHeader("Accept-Encoding", "identity");
            if (m_resumeOffset > 0) {
                request.setRawHeader("Range", "bytes=" + QByteArray::number(m_resumeOffset) + '-');
                request.setRawHeader("If-Range", m_validator);
            }
            m_downloadReply = m_network.get(request);
            m_downloadReply->setReadBufferSize(256 * 1024);
            connect(m_downloadReply, &QIODevice::readyRead, this, &Catalog::readDownload);
            connect(m_downloadReply, &QNetworkReply::finished, this, &Catalog::finishDownload);
            reloadPausedDownloads();
        } else {
            m_downloadError = tr("Could not open the download file. %1").arg(m_file.errorString());
            m_downloadLock.reset();
        }
    }
    emit downloadChanged();
}

void Catalog::discardDownload(const QUrl &url)
{
    if (std::none_of(m_pausedDownloads.cbegin(), m_pausedDownloads.cend(), [&url](const QVariant &entry) {
        return entry.toMap().value(QStringLiteral("url")).toUrl() == url;
    })) {
        return;
    }

    const auto part = partialPath(url);
    QLockFile lock(part + QStringLiteral(".lock"));
    if (!lock.tryLock() || (QFileInfo::exists(part) && !QFile::remove(part))) {
        m_downloadError = tr("Could not remove the unfinished download.");
        emit downloadChanged();
        return;
    }
    QSettings settings;
    settings.remove(transferKey(url));
    reloadPausedDownloads();
}

bool Catalog::acceptDownloadResponse()
{
    const auto &reply = *m_downloadReply;
    const auto status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto length = reply.header(QNetworkRequest::ContentLengthHeader).toLongLong();
    const auto encoding = reply.rawHeader("Content-Encoding").trimmed().toLower();
    if ((!encoding.isEmpty() && encoding != "identity") || (status != 200 && status != 206)) {
        return false;
    }

    QSettings settings;
    if (status == 206) {
        static const QRegularExpression range(QStringLiteral(R"(^bytes (\d+)-(\d+)/(\d+)$)"));
        const auto parts = range.match(QString::fromLatin1(reply.rawHeader("Content-Range")).trimmed());
        bool startOk = false;
        bool endOk = false;
        bool totalOk = false;
        const auto start = parts.captured(1).toLongLong(&startOk);
        const auto end = parts.captured(2).toLongLong(&endOk);
        const auto total = parts.captured(3).toLongLong(&totalOk);
        const auto echoed = reply.rawHeader(m_validator.startsWith('"') ? "ETag" : "Last-Modified").trimmed();
        if (m_resumeOffset <= 0 || !startOk || !endOk || !totalOk || start != m_resumeOffset
            || start > end || end >= total || (m_expectedSize > 0 && total != m_expectedSize)
            || (length > 0 && end - start + 1 != length) || (!echoed.isEmpty() && echoed != m_validator)
            || !m_file.seek(start)) {
            m_discardPartial = true;
            return false;
        }
        m_expectedSize = total;
        m_responseEnd = end + 1;
    } else {
        if ((m_resumeOffset == 0 && m_expectedSize > 0 && length > 0 && length != m_expectedSize)
            || !m_file.resize(0) || !m_file.seek(0)) {
            return false;
        }
        m_received = 0;
        if (m_resumeOffset > 0 || m_expectedSize <= 0) {
            m_expectedSize = length;
        }
        m_responseEnd = length > 0 ? length : -1;
        m_validator = responseValidator(reply);
    }

    const auto key = transferKey(m_downloadUrl);
    if (m_validator.isEmpty()) {
        settings.remove(key);
    } else {
        settings.setValue(key, QVariantMap{{QStringLiteral("url"), m_downloadUrl},
                                          {QStringLiteral("title"), m_downloadTitle},
                                          {QStringLiteral("size"), m_expectedSize},
                                          {QStringLiteral("validator"), m_validator}});
    }
    settings.sync();
    m_responseAccepted = true;
    return true;
}

void Catalog::cancelDownload()
{
    if (m_downloadReply) {
        m_cancelled = true;
        m_downloadReply->abort();
    }
}

void Catalog::readDownload()
{
    if (m_cancelled || !m_downloadError.isEmpty()) {
        return;
    }
    if (!m_responseAccepted && !acceptDownloadResponse()) {
        m_downloadError = tr("The server returned an invalid archive download response.");
    } else {
        const auto data = m_downloadReply->readAll();
        if ((m_responseEnd > 0 && data.size() > m_responseEnd - m_received)
            || (m_expectedSize > 0 && data.size() > m_expectedSize - m_received)) {
            m_discardPartial = true;
            m_downloadError = tr("The download exceeded the advertised archive size.");
        } else if (m_file.write(data) != data.size()) {
            m_downloadError = tr("Could not write the archive. %1").arg(m_file.errorString());
        } else {
            m_received += data.size();
        }
    }
    if (!m_downloadError.isEmpty() && !m_downloadReply->isFinished()) {
        m_downloadReply->abort();
        return;
    }
    if (!m_progressUpdate.isValid() || m_progressUpdate.elapsed() >= 125) {
        m_progressUpdate.start();
        QTimer::singleShot(125, this, [this] {
            if (downloading()) {
                emit downloadChanged();
            }
        });
    }
}

void Catalog::finishDownload()
{
    auto *reply = m_downloadReply;
    if (reply->bytesAvailable() > 0 && reply->error() == QNetworkReply::NoError) {
        readDownload();
    }
    reply->deleteLater();
    m_downloadReply = nullptr;
    if (m_cancelled) {
        m_downloadError = m_validator.isEmpty() || m_file.size() == 0
            ? tr("Download stopped. Start it again from the catalogue.") : tr("Download paused.");
    } else if (m_downloadError.isEmpty()) {
        if (reply->error() != QNetworkReply::NoError) {
            m_downloadError = tr("Could not download the archive. %1").arg(reply->errorString());
        } else if (!m_responseAccepted || (m_expectedSize > 0 && m_received != m_expectedSize) || !m_file.flush()) {
            m_downloadError = tr("The archive download was incomplete.");
        } else {
            m_file.close();
            if (!isZim(m_file.fileName())) {
                m_discardPartial = true;
                m_downloadError = tr("The downloaded file could not be opened as a ZIM archive.");
            } else if (!m_file.rename(m_destination)) {
                m_downloadError = tr("Could not save the archive. %1").arg(m_file.errorString());
            } else {
                m_savedArchive = QUrl::fromLocalFile(m_destination);
            }
        }
    }
    m_file.close();
    if (!m_savedArchive.isEmpty() || m_discardPartial || m_validator.isEmpty() || m_file.size() == 0) {
        if (m_savedArchive.isEmpty()) {
            m_file.remove();
        }
        QSettings settings;
        settings.remove(transferKey(m_downloadUrl));
    }
    m_downloadLock.reset();
    m_downloadUrl.clear();
    reloadPausedDownloads();
    if (!m_savedArchive.isEmpty()) {
        emit archiveSaved(m_savedArchive, m_downloadTitle);
    }
    emit downloadChanged();
}
