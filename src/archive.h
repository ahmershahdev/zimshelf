// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QWebEngineUrlSchemeHandler>

#include <atomic>
#include <memory>
#include <string>

namespace zim {
class Archive;
}

class ArchiveReader final : public QWebEngineUrlSchemeHandler
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title NOTIFY archiveChanged)
    Q_PROPERTY(QUrl home READ home NOTIFY archiveChanged)
    Q_PROPERTY(QUrl source READ source NOTIFY archiveChanged)
    Q_PROPERTY(QString sourceKey READ sourceKey NOTIFY archiveChanged)
    Q_PROPERTY(bool hasFullText READ hasFullText NOTIFY archiveChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY resultsChanged)
    Q_PROPERTY(QString readerScript READ readerScript CONSTANT)

public:
    ArchiveReader();
    static constexpr auto scheme = "zimshelf";

    QString title() const { return m_title; }
    QUrl home() const { return m_home; }
    QUrl source() const { return m_source; }
    QString sourceKey() const { return m_source.toString(QUrl::FullyEncoded); }
    QString error() const { return m_error; }
    QVariantList results() const { return m_results; }
    bool searching() const { return m_searching; }
    bool hasFullText() const { return m_hasFullText; }
    QString readerScript() const { return m_readerScript; }

    Q_INVOKABLE bool open(const QUrl &source);
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void searchLibrary(const QString &query, const QVariantList &archives);
    Q_INVOKABLE bool owns(const QUrl &url) const;
    Q_INVOKABLE QString articleReference(const QUrl &url) const;
    Q_INVOKABLE QUrl articleUrl(const QString &reference) const;
    void requestStarted(QWebEngineUrlRequestJob *job) override;

signals:
    void archiveChanged();
    void errorChanged();
    void resultsChanged();

private:
    static QUrl entryUrl(const QString &host, const std::string &path);
    void startSearch(const QString &query, const QVariantList &archives, bool acrossLibrary);
    void setError(const QString &message);

    std::shared_ptr<const zim::Archive> m_archive;
    QString m_title;
    QUrl m_home;
    QUrl m_source;
    QString m_error;
    QByteArray m_articleStyle;
    QString m_readerScript;
    QVariantList m_results;
    quint64 m_searchGeneration = 0;
    std::shared_ptr<std::atomic_bool> m_cancelSearch;
    bool m_searching = false;
    bool m_searchAcrossLibrary = false;
    bool m_hasFullText = false;
};
