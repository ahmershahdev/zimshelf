// SPDX-License-Identifier: GPL-3.0-or-later
#include "archive.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QRegularExpression>
#include <QUuid>
#include <QWebEngineUrlRequestJob>
#include <QtConcurrentRun>

#include <zim/archive.h>
#include <zim/entry.h>
#include <zim/item.h>
#include <zim/search.h>
#include <zim/search_iterator.h>
#include <zim/suggestion.h>

namespace {
constexpr auto bookmarkHost = "archive";

struct SearchOutcome {
    QVariantList results;
    QString error;
};

template<typename Append>
void collectMatches(const zim::Archive &archive, const std::string &term, int limit, Append append)
{
    if (archive.hasFulltextIndex()) {
        zim::Searcher searcher(archive);
        const auto matches = searcher.search(zim::Query().setQuery(term)).getResults(0, limit);
        for (auto it = matches.begin(); it != matches.end(); ++it) {
            append(it.getTitle(), it.getPath());
        }
    } else {
        zim::SuggestionSearcher searcher(archive);
        const auto matches = searcher.suggest(term).getResults(0, limit);
        for (const auto &match : matches) {
            append(match.getTitle(), match.getPath());
        }
    }
}
}

ArchiveReader::ArchiveReader()
{
    QFile style(QStringLiteral(":/assets/reader.css"));
    if (style.open(QIODevice::ReadOnly)) {
        m_articleStyle = "<style>" + style.readAll() + "</style>";
    }
    QFile script(QStringLiteral(":/assets/reader.js"));
    if (script.open(QIODevice::ReadOnly)) {
        m_readerScript = QString::fromUtf8(script.readAll());
    }
}

QUrl ArchiveReader::entryUrl(const QString &host, const std::string &path)
{
    QUrl url;
    url.setScheme(QLatin1String(scheme));
    url.setHost(host);
    url.setPath(QLatin1Char('/') + QString::fromStdString(path), QUrl::DecodedMode);
    return url;
}

bool ArchiveReader::open(const QUrl &source)
{
    const auto path = source.toLocalFile();
    const QFileInfo file(path);
    if (!source.isLocalFile() || !file.isFile() || !file.isReadable()) {
        setError(tr("Choose a readable ZIM file."));
        return false;
    }

    try {
        const auto canonicalPath = file.canonicalFilePath();
        const auto archivePath = canonicalPath.isEmpty() ? file.absoluteFilePath() : canonicalPath;
        auto candidate = std::make_shared<zim::Archive>(archivePath.toStdString());
        const auto host = QUuid::createUuid().toString(QUuid::WithoutBraces);
        auto home = entryUrl(host, "");
        if (candidate->hasMainEntry()) {
            try {
                home = entryUrl(host, candidate->getMainEntry().getItem(true).getPath());
            } catch (const std::exception &) {
                // Keep the archive searchable if its start page is missing or broken.
            }
        }

        QString title;
        try {
            title = QString::fromStdString(candidate->getMetadata("Title")).trimmed();
        } catch (const std::exception &) {
        }

        m_hasFullText = candidate->hasFulltextIndex();
        m_archive = std::move(candidate);
        m_home = home;
        m_source = QUrl::fromLocalFile(archivePath);
        const auto baseName = file.completeBaseName();
        m_title = title.isEmpty() ? (baseName.isEmpty() ? file.fileName() : baseName) : title;
        if (m_searchAcrossLibrary) {
            setError({});
        } else {
            search({});
        }
        emit archiveChanged();
        return true;
    } catch (const std::exception &) {
        setError(tr("This file could not be opened as a ZIM archive."));
        return false;
    }
}

bool ArchiveReader::owns(const QUrl &url) const
{
    return m_archive && url.scheme() == QLatin1String(scheme) && url.host() == m_home.host();
}

QString ArchiveReader::articleReference(const QUrl &url) const
{
    if (!owns(url)) {
        return {};
    }

    auto reference = url;
    reference.setHost(QLatin1String(bookmarkHost));
    return reference.toString(QUrl::FullyEncoded);
}

QUrl ArchiveReader::articleUrl(const QString &reference) const
{
    auto url = QUrl::fromEncoded(reference.toUtf8(), QUrl::StrictMode);
    if (!m_archive || !url.isValid() || url.scheme() != QLatin1String(scheme)
        || url.host() != QLatin1String(bookmarkHost) || !url.path().startsWith(QLatin1Char('/'))) {
        return {};
    }

    url.setHost(m_home.host());
    return url;
}

void ArchiveReader::search(const QString &query)
{
    startSearch(query, {}, false);
}

void ArchiveReader::searchLibrary(const QString &query, const QVariantList &archives)
{
    startSearch(query, archives, true);
}

void ArchiveReader::startSearch(const QString &query, const QVariantList &archives, bool acrossLibrary)
{
    const auto generation = ++m_searchGeneration;
    if (m_cancelSearch) {
        m_cancelSearch->store(true, std::memory_order_relaxed);
    }
    m_cancelSearch = std::make_shared<std::atomic_bool>(false);
    m_searchAcrossLibrary = acrossLibrary;
    const auto term = query.trimmed().toStdString();
    m_results.clear();
    m_searching = !term.empty() && (acrossLibrary ? !archives.isEmpty() : bool(m_archive));
    setError({});
    emit resultsChanged();
    if (!m_searching) {
        return;
    }

    auto *watcher = new QFutureWatcher<SearchOutcome>(this);
    connect(watcher, &QFutureWatcher<SearchOutcome>::finished, this, [this, watcher, generation] {
        const auto outcome = watcher->result();
        watcher->deleteLater();
        if (generation != m_searchGeneration) {
            return;
        }
        m_results = outcome.results;
        m_searching = false;
        setError(outcome.error);
        emit resultsChanged();
    });

    watcher->setFuture(QtConcurrent::run([archive = m_archive, currentSource = m_source, host = m_home.host(),
                                         term, archives, acrossLibrary, cancelled = m_cancelSearch] {
        SearchOutcome outcome;
        if (cancelled->load(std::memory_order_relaxed)) {
            return outcome;
        }
        if (!acrossLibrary) {
            try {
                collectMatches(*archive, term, 60, [&outcome, &host](const auto &title, const auto &path) {
                    outcome.results.append(QVariantMap{{QStringLiteral("title"), QString::fromStdString(title)},
                                                       {QStringLiteral("url"), entryUrl(host, path)}});
                });
            } catch (const std::exception &) {
                outcome.error = tr("The archive could not be searched.");
            }
            return outcome;
        }

        constexpr auto perArchive = 12;
        constexpr auto maxResults = 180;
        int searched = 0;
        for (const auto &record : archives) {
            if (cancelled->load(std::memory_order_relaxed) || outcome.results.size() >= maxResults) {
                break;
            }
            const auto details = record.toMap();
            const auto source = details.value(QStringLiteral("source")).toUrl();
            const auto archiveTitle = details.value(QStringLiteral("title")).toString();
            if (!source.isLocalFile()) {
                continue;
            }
            try {
                const auto active = source == currentSource && archive
                    ? archive : std::make_shared<const zim::Archive>(source.toLocalFile().toStdString());
                collectMatches(*active, term, perArchive, [&](const auto &title, const auto &path) {
                    if (outcome.results.size() < maxResults) {
                        outcome.results.append(QVariantMap{
                            {QStringLiteral("title"), QString::fromStdString(title)},
                            {QStringLiteral("archiveTitle"), archiveTitle},
                            {QStringLiteral("source"), source},
                            {QStringLiteral("article"), entryUrl(QLatin1String(bookmarkHost), path).toString(QUrl::FullyEncoded)}});
                    }
                });
                ++searched;
            } catch (const std::exception &) {
            }
        }
        if (searched == 0 && !cancelled->load(std::memory_order_relaxed)) {
            outcome.error = tr("None of the saved archives could be searched. Check their file locations.");
        }
        return outcome;
    }));
}

void ArchiveReader::requestStarted(QWebEngineUrlRequestJob *job)
{
    const auto url = job->requestUrl();
    if (!owns(url) || job->requestMethod() != "GET") {
        job->fail(QWebEngineUrlRequestJob::RequestDenied);
        return;
    }

    try {
        auto path = url.path().mid(1);
        if (url.hasQuery()) {
            const auto withQuery = path + QLatin1Char('?') + url.query(QUrl::FullyDecoded);
            if (m_archive->hasEntryByPath(withQuery.toStdString())) {
                path = withQuery;
            }
        }
        const auto entry = path.isEmpty() ? m_archive->getMainEntry() : m_archive->getEntryByPath(path.toStdString());
        if (entry.isRedirect()) {
            auto target = entryUrl(url.host(), entry.getItem(true).getPath());
            target.setFragment(url.fragment());
            job->redirect(target);
            return;
        }

        const auto item = entry.getItem();
        const auto blob = item.getData();
        auto mimeType = QByteArray::fromStdString(item.getMimetype());
        auto data = QByteArray(blob.data(), static_cast<qsizetype>(blob.size()));
        if (mimeType.split(';').first().trimmed().compare("text/html", Qt::CaseInsensitive) == 0) {
            // Keep the archive's doctype and declarations in place.
            static const QRegularExpression closingHead(QStringLiteral(R"(</head\s*>)"),
                                                         QRegularExpression::CaseInsensitiveOption);
            const auto match = closingHead.match(QString::fromLatin1(data.left(32768)));
            if (match.hasMatch()) {
                data.insert(match.capturedStart(), m_articleStyle);
            } else {
                const auto declarationEnd = data.startsWith("<!DOCTYPE") || data.startsWith("<!doctype")
                    ? data.indexOf('>') + 1 : 0;
                data.insert(declarationEnd, m_articleStyle);
            }
        }
        auto *body = new QBuffer(job);
        body->setData(std::move(data));
        body->open(QIODevice::ReadOnly);
        job->reply(mimeType, body);
    } catch (const std::exception &) {
        job->fail(QWebEngineUrlRequestJob::UrlNotFound);
    }
}

void ArchiveReader::setError(const QString &message)
{
    if (m_error != message) {
        m_error = message;
        emit errorChanged();
    }
}
