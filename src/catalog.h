// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QFile>
#include <QElapsedTimer>
#include <QLockFile>
#include <QNetworkAccessManager>
#include <QVariantList>

#include <memory>

class QNetworkReply;

class Catalog final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY catalogChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY catalogChanged)
    Q_PROPERTY(bool hasMore READ hasMore NOTIFY catalogChanged)
    Q_PROPERTY(QString catalogError READ catalogError NOTIFY catalogChanged)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadChanged)
    Q_PROPERTY(QString downloadTitle READ downloadTitle NOTIFY downloadChanged)
    Q_PROPERTY(QString downloadError READ downloadError NOTIFY downloadChanged)
    Q_PROPERTY(double progress READ progress NOTIFY downloadChanged)
    Q_PROPERTY(QString transferProgress READ transferProgress NOTIFY downloadChanged)
    Q_PROPERTY(QUrl savedArchive READ savedArchive NOTIFY downloadChanged)
    Q_PROPERTY(QVariantList pausedDownloads READ pausedDownloads NOTIFY pausedDownloadsChanged)

public:
    explicit Catalog(const QUrl &feed = QUrl(QStringLiteral("https://opds.library.kiwix.org/catalog/v2/entries")));

    QVariantList entries() const { return m_entries; }
    bool loading() const { return m_feedReply != nullptr; }
    bool hasMore() const { return m_hasMore; }
    QString catalogError() const { return m_catalogError; }
    bool downloading() const { return m_downloadReply != nullptr; }
    QString downloadTitle() const { return m_downloadTitle; }
    QString downloadError() const { return m_downloadError; }
    double progress() const;
    QString transferProgress() const;
    QUrl savedArchive() const { return m_savedArchive; }
    QVariantList pausedDownloads() const { return m_pausedDownloads; }

    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void download(const QUrl &url);
    Q_INVOKABLE void cancelDownload();
    Q_INVOKABLE void discardDownload(const QUrl &url);
    Q_INVOKABLE QVariantMap storageDetails() const;

signals:
    void catalogChanged();
    void downloadChanged();
    void pausedDownloadsChanged();
    void archiveSaved(const QUrl &source, const QString &title);

private:
    void fetchPage();
    void reloadPausedDownloads();
    bool acceptDownloadResponse();
    void readDownload();
    void finishDownload();

    const QUrl m_feed;
    QNetworkReply *m_feedReply = nullptr;
    QNetworkReply *m_downloadReply = nullptr;
    QByteArray m_feedData;
    QVariantList m_entries;
    QString m_query;
    QString m_catalogError;
    int m_offset = 0;
    bool m_hasMore = false;
    QVariantList m_pausedDownloads;
    std::unique_ptr<QLockFile> m_downloadLock;
    QFile m_file;
    QUrl m_downloadUrl;
    QString m_destination;
    QString m_downloadTitle;
    QString m_downloadError;
    qint64 m_expectedSize = 0;
    qint64 m_received = 0;
    qint64 m_resumeOffset = 0;
    qint64 m_responseEnd = -1;
    QByteArray m_validator;
    bool m_responseAccepted = false;
    bool m_discardPartial = false;
    bool m_cancelled = false;
    QUrl m_savedArchive;
    QElapsedTimer m_progressUpdate;
    QNetworkAccessManager m_network;
};
