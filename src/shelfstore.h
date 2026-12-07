// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class QSettings;

class ShelfStore final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList archives READ archives NOTIFY shelfChanged)
    Q_PROPERTY(QVariantList bookmarks READ bookmarks NOTIFY shelfChanged)
    Q_PROPERTY(QVariantList collections READ collections NOTIFY collectionsChanged)
    Q_PROPERTY(QVariantList highlights READ highlights NOTIFY highlightsChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(int readerFontSize READ readerFontSize NOTIFY readerPreferencesChanged)
    Q_PROPERTY(int readerLineSpacing READ readerLineSpacing NOTIFY readerPreferencesChanged)
    Q_PROPERTY(bool darkReader READ darkReader NOTIFY readerPreferencesChanged)

public:
    ShelfStore();

    QVariantList archives() const { return m_archives; }
    QVariantList bookmarks() const { return m_bookmarks; }
    QVariantList collections() const { return m_collections; }
    QVariantList highlights() const { return m_highlights; }
    QString error() const { return m_error; }
    int readerFontSize() const { return m_readerFontSize; }
    int readerLineSpacing() const { return m_readerLineSpacing; }
    bool darkReader() const { return m_darkReader; }

    void rememberArchive(const QUrl &source, const QString &title);
    Q_INVOKABLE void removeArchive(const QUrl &source);
    Q_INVOKABLE void setBookmark(const QUrl &source, const QString &article, const QString &title,
                                 const QString &archiveTitle, bool saved, double position = 0);
    Q_INVOKABLE void addHighlight(const QUrl &source, const QString &article, const QString &title,
                                  const QString &archiveTitle, const QVariantMap &anchor);
    Q_INVOKABLE void removeHighlight(const QUrl &source, const QString &id);
    Q_INVOKABLE QVariantMap readingPosition(const QUrl &source) const;
    Q_INVOKABLE void saveReadingPosition(const QUrl &source, const QString &article, double position);
    Q_INVOKABLE void setReaderPreferences(int fontSize, int lineSpacing, bool dark);
    Q_INVOKABLE QString createCollection(const QString &name);
    Q_INVOKABLE void renameCollection(const QString &id, const QString &name);
    Q_INVOKABLE void removeCollection(const QString &id);
    Q_INVOKABLE void addToCollection(const QString &id, const QUrl &source, const QString &article,
                                    const QString &title, const QString &archiveTitle);
    Q_INVOKABLE void editCollectionItem(const QString &id, int index, const QString &note);
    Q_INVOKABLE void moveCollectionItem(const QString &id, int index, int direction);
    Q_INVOKABLE void removeCollectionItem(const QString &id, int index);

signals:
    void shelfChanged();
    void errorChanged();
    void readerPreferencesChanged();
    void collectionsChanged();
    void highlightsChanged();

private:
    void sync(QSettings &settings);
    void updateError(const QSettings &settings);
    void syncHighlights(QSettings &settings);
    bool saveCollections(const QVariantList &collections);
    int collectionIndex(const QString &id) const;
    void updateCollectionItems(int index, const QVariantList &items);

    QVariantList m_archives;
    QVariantList m_bookmarks;
    QVariantList m_collections;
    QVariantList m_highlights;
    QString m_error;
    int m_readerFontSize = 17;
    int m_readerLineSpacing = 160;
    bool m_darkReader = false;
};
