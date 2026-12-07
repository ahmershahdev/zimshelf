// SPDX-License-Identifier: GPL-3.0-or-later
#include "catalog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QNetworkReply>
#include <QStandardPaths>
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
}

void Catalog::search(const QString &query)
{
    if (auto *previous = std::exchange(m_feedReply, nullptr)) {
        previous->abort();
    }
    m_query = query.trimmed();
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

double Catalog::progress() const
{
    return m_expectedSize > 0 ? std::min(1.0, double(m_received) / double(m_expectedSize)) : -1.0;
}

void Catalog::download(const QUrl &url)
{
    if (downloading()) {
        return;
    }
    const auto selected = std::find_if(m_entries.cbegin(), m_entries.cend(), [&url](const QVariant &entry) {
        return entry.toMap().value(QStringLiteral("url")).toUrl() == url;
    });
    const auto fileName = url.fileName();
    if (selected == m_entries.cend() || !isHttps(url) || fileName.contains(QLatin1Char('/'))
        || fileName.contains(QLatin1Char('\\')) || !fileName.endsWith(QLatin1String(".zim"), Qt::CaseInsensitive)) {
        return;
    }

    const auto entry = selected->toMap();
    m_savedArchive.clear();
    m_downloadError.clear();
    m_downloadTitle = entry.value(QStringLiteral("title")).toString();
    m_cancelled = false;
    m_received = 0;
    m_expectedSize = entry.value(QStringLiteral("size")).toLongLong();

    const auto dataLocation = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QDir folder(QDir(dataLocation).filePath(QStringLiteral("archives")));
    m_destination = folder.filePath(fileName);
    if (dataLocation.isEmpty() || !QDir().mkpath(folder.path())) {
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
        m_file = std::make_unique<QTemporaryFile>(folder.filePath(QStringLiteral(".download-XXXXXX")));
        if (m_file->open()) {
            m_downloadReply = m_network.get(requestFor(url));
            m_downloadReply->setReadBufferSize(256 * 1024);
            connect(m_downloadReply, &QIODevice::readyRead, this, &Catalog::readDownload);
            connect(m_downloadReply, &QNetworkReply::finished, this, &Catalog::finishDownload);
        } else {
            m_downloadError = tr("Could not create the download file. %1").arg(m_file->errorString());
            m_file.reset();
        }
    }
    emit downloadChanged();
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
    if (m_expectedSize <= 0) {
        m_expectedSize = m_downloadReply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
    }
    const auto data = m_downloadReply->readAll();
    if (m_file->write(data) != data.size()) {
        m_downloadError = tr("Could not write the archive. %1").arg(m_file->errorString());
    } else {
        m_received += data.size();
        if (m_expectedSize > 0 && m_received > m_expectedSize) {
            m_downloadError = tr("The download exceeded the advertised archive size.");
        }
    }
    if (!m_downloadError.isEmpty() && !m_downloadReply->isFinished()) {
        m_downloadReply->abort();
        return;
    }
    emit downloadChanged();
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
        m_downloadError = tr("Download cancelled.");
    } else if (m_downloadError.isEmpty()) {
        if (reply->error() != QNetworkReply::NoError) {
            m_downloadError = tr("Could not download the archive. %1").arg(reply->errorString());
        } else if ((m_expectedSize > 0 && m_received != m_expectedSize) || !m_file->flush()) {
            m_downloadError = tr("The archive download was incomplete.");
        } else {
            m_file->close();
            if (!isZim(m_file->fileName())) {
                m_downloadError = tr("The downloaded file could not be opened as a ZIM archive.");
            } else if (!m_file->rename(m_destination)) {
                m_downloadError = tr("Could not save the archive. %1").arg(m_file->errorString());
            } else {
                m_file->setAutoRemove(false);
                m_savedArchive = QUrl::fromLocalFile(m_destination);
            }
        }
    }
    m_file.reset();
    if (!m_savedArchive.isEmpty()) {
        emit archiveSaved(m_savedArchive, m_downloadTitle);
    }
    emit downloadChanged();
}
