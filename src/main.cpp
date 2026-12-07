// SPDX-License-Identifier: GPL-3.0-or-later
#include "archive.h"
#include "catalog.h"
#include "shelfstore.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWebEngineProfile>
#include <QWebEngineUrlRequestInfo>
#include <QWebEngineUrlRequestInterceptor>
#include <QWebEngineUrlScheme>
#include <QtWebEngineQuick>

#include <cstdlib>

namespace {
class OfflineRequests final : public QWebEngineUrlRequestInterceptor
{
    void interceptRequest(QWebEngineUrlRequestInfo &request) override
    {
        const auto scheme = request.requestUrl().scheme();
        if (scheme != QLatin1String(ArchiveReader::scheme) && scheme != QLatin1String("data")
            && request.requestUrl() != QUrl(QStringLiteral("about:blank"))) {
            request.block(true);
        }
    }
};
}

int main(int argc, char *argv[])
{
    QWebEngineUrlScheme archiveScheme(ArchiveReader::scheme);
    archiveScheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    QWebEngineUrlScheme::registerScheme(archiveScheme);

    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("ZimShelf"));
    QCoreApplication::setOrganizationName(QStringLiteral("ZimShelf"));
    QCoreApplication::setApplicationVersion(QStringLiteral(ZIMSHELF_VERSION));
#ifdef ZIMSHELF_DESKTOP_ID
    QGuiApplication::setDesktopFileName(QStringLiteral(ZIMSHELF_DESKTOP_ID));
#endif
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/zimshelf-logo.png")));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("An offline reader for ZIM archives"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("archive"), QStringLiteral("A local ZIM archive to open."));
    parser.process(app);

    ArchiveReader archive;
    Catalog catalog;
    ShelfStore shelf;
    QObject::connect(&archive, &ArchiveReader::archiveChanged, &shelf, [&archive, &shelf] {
        shelf.rememberArchive(archive.source(), archive.title());
    });
    QObject::connect(&catalog, &Catalog::archiveSaved, &shelf, &ShelfStore::rememberArchive);
    OfflineRequests offline;
    auto *profile = QQuickWebEngineProfile::defaultProfile();
    profile->installUrlSchemeHandler(ArchiveReader::scheme, &archive);
    profile->setUrlRequestInterceptor(&offline);

    const auto arguments = parser.positionalArguments();
    if (!arguments.isEmpty()) {
        archive.open(QUrl::fromLocalFile(arguments.first()));
    }

    int status;
    {
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{QStringLiteral("archive"), QVariant::fromValue(&archive)},
                                     {QStringLiteral("catalog"), QVariant::fromValue(&catalog)},
                                     {QStringLiteral("shelf"), QVariant::fromValue(&shelf)}});
        engine.loadFromModule(QStringLiteral("ZimShelf"), QStringLiteral("Main"));
        status = engine.rootObjects().isEmpty() ? EXIT_FAILURE : app.exec();
    }

    profile->setUrlRequestInterceptor(nullptr);
    profile->removeUrlSchemeHandler(&archive);
    return status;
}
