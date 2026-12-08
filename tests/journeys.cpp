// SPDX-License-Identifier: GPL-3.0-or-later
#include "archive.h"
#include "catalog.h"
#include "shelfstore.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QSet>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QThread>

namespace {
void check(bool passed, const char *message)
{
    if (!passed) {
        qFatal("%s", message);
    }
}

template<typename Condition>
void waitFor(Condition done, const char *message)
{
    QElapsedTimer time;
    time.start();
    while (!done() && time.elapsed() < 15000) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    check(done(), message);
}

const auto fern = QStringLiteral("zimshelf://archive/topics/fern.html");

void reader(const QUrl &first, const QUrl &second)
{
    ArchiveReader archive;
    check(archive.open(first), "Open a local archive");
    check(archive.owns(archive.home()), "The article belongs to the active archive");
    check(!archive.owns(QUrl("https://example.com")), "Outside URLs are not archive articles");
    const auto url = archive.articleUrl(fern);
    check(archive.articleReference(url) == fern, "Article references round-trip");
    check(archive.articleUrl("https://example.com").isEmpty(), "Reject outside article references");
    archive.search("spores");
    waitFor([&] { return !archive.searching(); }, "Search the current archive");
    check(!archive.results().isEmpty(), "Find article text");

    {
        ShelfStore shelf;
        shelf.saveReadingPosition(first, fern, 0.61);
        shelf.setReaderPreferences(21, 185, true);
    }
    ShelfStore shelf;
    const auto checkpoint = shelf.readingPosition(first);
    check(checkpoint.value("article").toString() == fern && checkpoint.value("position").toDouble() == 0.61,
          "Restore the article and scroll offset");
    check(shelf.readingPosition(second).isEmpty(), "Keep reading checkpoints separate");
    check(shelf.readerFontSize() == 21 && shelf.readerLineSpacing() == 185 && shelf.darkReader(),
          "Restore reader preferences");
}

void curator(const QUrl &first, const QUrl &second)
{
    QString id;
    {
        ShelfStore shelf;
        id = shelf.createCollection("  Field courses  ");
        check(!id.isEmpty() && shelf.createCollection("  ").isEmpty(), "Validate new collection names");
        shelf.renameCollection(id, "Offline references");
        shelf.addToCollection(id, first, fern, "Ferns", "Field atlas");
        shelf.addToCollection(id, first, fern, "Duplicate", "Field atlas");
        shelf.addToCollection(id, second, fern, "A second archive", "Reference atlas");
        shelf.editCollectionItem(id, 0, "Look under the frond");
        shelf.moveCollectionItem(id, 1, -1);
        shelf.setBookmark(first, fern, "Ferns", "Field atlas", true, 0.53);
        shelf.addHighlight(first, fern, "Ferns", "Field atlas", {{"start", 22}, {"quote", "spores"}});
        shelf.addHighlight(first, fern, "Ferns", "Field atlas", {{"start", 60}, {"quote", "spores"}});
        shelf.addHighlight(first, fern, "Ferns", "Field atlas", {{"start", -1}, {"quote", "invalid"}});
    }
    ShelfStore shelf;
    const auto collection = shelf.collections().value(0).toMap();
    const auto articles = collection.value("items").toList();
    check(collection.value("name").toString() == "Offline references", "Persist a renamed collection");
    check(articles.size() == 2 && articles.first().toMap().value("source").toUrl() == second,
          "Persist ordering without duplicate articles");
    check(articles.last().toMap().value("note").toString() == "Look under the frond", "Persist notes");
    check(shelf.bookmarks().value(0).toMap().value("position").toDouble() == 0.53, "Persist the bookmark position");
    check(shelf.highlights().size() == 2, "Persist highlights for repeated text at distinct positions");
    shelf.removeHighlight(first, shelf.highlights().first().toMap().value("id").toString());
    shelf.setBookmark(first, fern, "", "", false);
    shelf.removeCollectionItem(id, 0);
    check(shelf.collections().first().toMap().value("items").toList().size() == 1, "Remove one article");
    shelf.removeCollection(id);
    check(shelf.collections().isEmpty() && shelf.bookmarks().isEmpty() && shelf.highlights().size() == 1,
          "Remove saved records independently");
}

void librarian(const QUrl &first, const QUrl &second, const QUrl &missing, const QUrl &invalid)
{
    ShelfStore shelf;
    shelf.rememberArchive(first, "First");
    shelf.rememberArchive(second, "Second");
    shelf.rememberArchive(missing, "Missing");
    shelf.rememberArchive(invalid, "Invalid");
    shelf.refreshArchiveDetails(true);
    waitFor([&] { return !shelf.checkingArchives(); }, "Inspect registered archives");
    QVariantMap byTitle;
    for (const auto &entry : shelf.archiveDetails()) {
        const auto record = entry.toMap();
        byTitle.insert(record.value("title").toString(), record);
    }
    check(byTitle.value("First").toMap().value("status").toString() == "ready", "Report available archives");
    check(byTitle.value("Missing").toMap().value("status").toString() == "missing", "Report missing archives");
    check(byTitle.value("Invalid").toMap().value("status").toString() == "invalid", "Report invalid archives");
    check(shelf.archiveLanguages().size() == 2 && !shelf.archiveSize().isEmpty(), "Read languages and sizes");
    shelf.removeArchive(missing);
    shelf.removeArchive(invalid);
    check(shelf.archives().size() == 2, "Remove library entries");

    ArchiveReader archive;
    archive.searchLibrary("spores", shelf.archives());
    waitFor([&] { return !archive.searching(); }, "Search across the library");
    QSet<QUrl> sources;
    for (const auto &entry : archive.results()) {
        sources.insert(entry.toMap().value("source").toUrl());
    }
    check(sources.size() == 2 && sources.contains(first) && sources.contains(second), "Return hits from both archives");
    archive.searchLibrary("spores", {byTitle.value("Second")});
    waitFor([&] { return !archive.searching(); }, "Search a filtered subset");
    check(!archive.results().isEmpty(), "A matching archive remains after filtering");
    for (const auto &entry : archive.results()) {
        check(entry.toMap().value("source").toUrl() == second, "Filter narrows the archive set");
    }
    Catalog catalog;
    check(!catalog.storageDetails().value("availableBytes").toString().isEmpty(), "Report free disk space");
}

void downloader(const QUrl &source, const QUrl &feed, const QString &certificate)
{
    auto ssl = QSslConfiguration::defaultConfiguration();
    const auto authorities = QSslCertificate::fromPath(certificate);
    check(!authorities.isEmpty(), "Load the fixture certificate");
    ssl.addCaCertificates(authorities);
    QSslConfiguration::setDefaultConfiguration(ssl);
    QUrl url;
    {
        Catalog catalog(feed);
        catalog.search("error");
        waitFor([&] { return !catalog.loading(); }, "Read the malformed catalogue response");
        check(!catalog.catalogError().isEmpty() && catalog.entries().isEmpty(), "Report a malformed catalogue");
        catalog.search("spores + ferns & moss");
        catalog.search("spores + ferns & moss");
        waitFor([&] { return !catalog.loading(); }, "Load the catalogue");
        check(catalog.catalogError().isEmpty() && catalog.entries().size() == 1 && catalog.hasMore(),
              "Recover from an error and read the first page");
        url = catalog.entries().first().toMap().value("url").toUrl();
        catalog.loadMore();
        waitFor([&] { return !catalog.loading(); }, "Load the second catalogue page");
        check(catalog.entries().size() == 2 && !catalog.hasMore(), "Append results and stop at the last page");
        const auto spare = catalog.entries().last().toMap().value("url").toUrl();
        bool reported = false;
        QObject::connect(&catalog, &Catalog::downloadChanged, &catalog, [&] {
            reported |= catalog.downloading() && catalog.progress() > 0 && catalog.progress() < 1;
        });
        catalog.download(url);
        waitFor([&] { return reported; }, "Publish partial progress even while the server pauses");
        catalog.cancelDownload();
        waitFor([&] { return !catalog.downloading(); }, "Pause an active download");
        check(catalog.pausedDownloads().size() == 1, "Keep the partial archive");
        reported = false;
        catalog.download(spare);
        waitFor([&] { return reported; }, "Publish progress for a second download");
        catalog.cancelDownload();
        waitFor([&] { return !catalog.downloading(); }, "Pause the second download");
        check(catalog.pausedDownloads().size() == 2, "Keep both paused transfers");
        catalog.discardDownload(spare);
        check(catalog.pausedDownloads().size() == 1, "Discard only the selected transfer");
    }
    Catalog catalog(feed);
    ShelfStore shelf;
    QObject::connect(&catalog, &Catalog::archiveSaved, &shelf, &ShelfStore::rememberArchive);
    check(catalog.pausedDownloads().size() == 1, "Discover partial files in a new catalogue instance");
    catalog.download(url);
    waitFor([&] { return !catalog.downloading(); }, "Resume and finish a download");
    QFile original(source.toLocalFile());
    QFile downloaded(catalog.savedArchive().toLocalFile());
    check(original.open(QIODevice::ReadOnly) && downloaded.open(QIODevice::ReadOnly)
              && downloaded.readAll() == original.readAll(), "Save the complete archive without changing bytes");
    check(catalog.pausedDownloads().isEmpty(), "Remove the completed transfer from the queue");
    check(shelf.archives().size() == 1 && shelf.archives().first().toMap().value("source").toUrl() == catalog.savedArchive(),
          "Register the finished archive in the library");
    ArchiveReader archive;
    check(archive.open(catalog.savedArchive()) && archive.owns(archive.home()), "Open the downloaded archive offline");
}

void returningReader(const QUrl &first, const QUrl &second, const QUrl &missing, const QUrl &invalid)
{
    ArchiveReader archive;
    check(archive.open(first), "Open the first archive");
    const auto originalHome = archive.home();
    check(!archive.open(missing) && !archive.error().isEmpty(), "Report a missing archive");
    check(!archive.open(invalid) && !archive.error().isEmpty(), "Report an invalid archive");
    check(archive.source() == first && archive.home() == originalHome, "Keep reading after a failed open");
    check(archive.open(second) && archive.error().isEmpty(), "Recover by opening another archive");
    check(!archive.owns(originalHome), "Use a different reader origin after switching archives");

    archive.search("spores");
    archive.search("no-such-article-4e84cf");
    waitFor([&] { return !archive.searching(); }, "Finish the latest search");
    check(archive.results().isEmpty(), "Keep results from superseded searches out of the reader");

    {
        ShelfStore shelf;
        shelf.rememberArchive(first, "Field atlas");
        shelf.saveReadingPosition(first, fern, 0.53);
        shelf.setBookmark(first, fern, "Fern Field Notes", "Field atlas", true, 0.53);
        shelf.removeArchive(first);
        check(shelf.archives().isEmpty() && QFile::exists(first.toLocalFile()), "Remove only the library shortcut");
    }
    ShelfStore shelf;
    check(shelf.archives().isEmpty() && shelf.bookmarks().size() == 1, "Restore the bookmark after removal");
    check(shelf.readingPosition(first).value("article").toString() == fern, "Retain the reading checkpoint");
    check(archive.open(shelf.bookmarks().first().toMap().value("source").toUrl()), "Reopen the bookmarked archive");
    shelf.rememberArchive(archive.source(), archive.title());
    check(shelf.archives().size() == 1 && archive.owns(archive.articleUrl(fern)), "Restore access to the archived article");
}
}

int main(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    QCoreApplication::setOrganizationName("ZimShelfJourney");
    QCoreApplication::setApplicationName("ZimShelfJourney");
    const auto args = application.arguments();
    check(args.size() == 6, "Expected a persona, two archives and two scenario inputs");
    const auto first = QUrl::fromLocalFile(args.at(2));
    const auto second = QUrl::fromLocalFile(args.at(3));
    const auto persona = args.at(1);
    if (persona == "reader") {
        reader(first, second);
    } else if (persona == "curator") {
        curator(first, second);
    } else if (persona == "librarian") {
        librarian(first, second, QUrl::fromLocalFile(args.at(4)), QUrl::fromLocalFile(args.at(5)));
    } else if (persona == "downloader") {
        downloader(first, QUrl(args.at(4)), args.at(5));
    } else if (persona == "returning-reader") {
        returningReader(first, second, QUrl::fromLocalFile(args.at(4)), QUrl::fromLocalFile(args.at(5)));
    } else {
        qFatal("Unknown test persona");
    }
    qInfo("%s journey passed", qPrintable(persona));
}
