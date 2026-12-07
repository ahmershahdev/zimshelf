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
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    ShelfStore();

    QVariantList archives() const { return m_archives; }
    QVariantList bookmarks() const { return m_bookmarks; }
    QString error() const { return m_error; }

    void rememberArchive(const QUrl &source, const QString &title);
    Q_INVOKABLE void removeArchive(const QUrl &source);
    Q_INVOKABLE void setBookmark(const QUrl &source, const QString &article, const QString &title,
                                 const QString &archiveTitle, bool saved);
    Q_INVOKABLE QVariantMap readingPosition(const QUrl &source) const;
    Q_INVOKABLE void saveReadingPosition(const QUrl &source, const QString &article, double position);

signals:
    void shelfChanged();
    void errorChanged();

private:
    void sync(QSettings &settings);

    QVariantList m_archives;
    QVariantList m_bookmarks;
    QString m_error;
};
