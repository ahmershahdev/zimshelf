// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: library

    required property var shelf
    required property var catalog
    property int page: 0
    property bool catalogueVisited: false
    property bool collectionsVisited: false
    readonly property bool showingBookmarks: page === 1
    readonly property bool showingCatalog: page === 2
    readonly property bool showingCollections: page === 3
    readonly property bool showingHighlights: page === 4
    readonly property bool showingStorage: page === 5
    readonly property bool showingRecords: page < 2 || showingHighlights
    readonly property bool compact: width < 720
    readonly property var records: showingHighlights ? shelf.highlights : showingBookmarks ? shelf.bookmarks : shelf.archives

    signal importRequested()
    signal openRequested(string source, string article, real offset, string highlight)
    signal searchRequested()

    onPageChanged: {
        if (showingCatalog)
            catalogueVisited = true
        if (showingCollections)
            collectionsVisited = true
    }

    ColumnLayout {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: library.compact ? 22 : 38
        anchors.bottomMargin: 16
        width: Math.min(parent.width - (library.compact ? 32 : 80), 1056)
        spacing: 18

        RowLayout {
            Layout.fillWidth: true

            Text {
                Layout.fillWidth: true
                text: qsTr("Library")
                color: library.palette.windowText
                font.pixelSize: library.compact ? 30 : 40
                font.weight: Font.DemiBold
                textFormat: Text.PlainText
            }

            ShelfButton {
                visible: library.shelf.archives.length > 0
                text: qsTr("Search library")
                onClicked: library.searchRequested()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            visible: !library.compact

            ShelfButton {
                text: qsTr("Archives")
                horizontalPadding: library.compact ? 8 : 15
                primary: library.page === 0
                Accessible.checkable: true
                Accessible.checked: primary
                onClicked: library.page = 0
            }

            ShelfButton {
                text: qsTr("Bookmarks")
                horizontalPadding: library.compact ? 8 : 15
                primary: library.showingBookmarks
                Accessible.checkable: true
                Accessible.checked: primary
                onClicked: library.page = 1
            }

            ShelfButton {
                text: qsTr("Catalogue")
                horizontalPadding: library.compact ? 8 : 15
                primary: library.showingCatalog
                Accessible.checkable: true
                Accessible.checked: primary
                onClicked: library.page = 2
            }

            ShelfButton {
                text: qsTr("Collections")
                primary: library.showingCollections
                Accessible.checkable: true
                Accessible.checked: primary
                onClicked: library.page = 3
            }

            ShelfButton {
                text: qsTr("Highlights")
                primary: library.showingHighlights
                Accessible.checkable: true
                Accessible.checked: primary
                onClicked: library.page = 4
            }

            ShelfButton {
                text: qsTr("Storage")
                primary: library.showingStorage
                Accessible.checkable: true
                Accessible.checked: primary
                onClicked: library.page = 5
            }
        }

        Controls.ComboBox {
            visible: library.compact
            Layout.fillWidth: true
            model: [qsTr("Archives"), qsTr("Bookmarks"), qsTr("Catalogue"), qsTr("Collections"),
                    qsTr("Highlights"), qsTr("Storage")]
            currentIndex: library.page
            Accessible.name: qsTr("Library section")
            onActivated: index => library.page = index
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: library.palette.mid
        }

        Text {
            visible: library.showingRecords && library.records.length === 0
            Layout.fillWidth: true
            text: library.showingHighlights ? qsTr("Select a passage in the reader, then choose Highlight selection from Save options.")
                : library.showingBookmarks ? qsTr("No bookmarks yet. Use Save page while reading.")
                                          : qsTr("Open a ZIM file to add it to your library.")
            color: library.palette.placeholderText
            font.pixelSize: 15
            wrapMode: Text.WordWrap
        }

        ShelfButton {
            visible: library.page === 0 && library.records.length === 0
            text: qsTr("Choose a ZIM file")
            primary: true
            onClicked: library.importRequested()
        }

        ListView {
            id: list

            visible: library.showingRecords
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: library.records
            clip: true
            spacing: 8
            reuseItems: true
            Controls.ScrollBar.vertical: ShelfScrollBar { x: list.width - width }

            delegate: Rectangle {
                id: card

                required property var modelData
                width: Math.max(0, list.width - (list.contentHeight > list.height ? 18 : 0))
                height: Math.max(74, row.implicitHeight + 24)
                color: library.palette.base
                border.color: library.palette.mid
                radius: 12

                RowLayout {
                    id: row
                    anchors.fill: parent
                    anchors.margins: library.compact ? 9 : 14
                    spacing: library.compact ? 6 : 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 4

                        Text {
                            Layout.fillWidth: true
                            text: card.modelData.title
                            textFormat: Text.PlainText
                            color: library.palette.windowText
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: library.showingBookmarks || library.showingHighlights ? card.modelData.archiveTitle : (card.modelData.location || card.modelData.source)
                            textFormat: Text.PlainText
                            color: library.palette.placeholderText
                            font.pixelSize: 13
                            elide: Text.ElideMiddle
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: library.showingHighlights
                            text: card.modelData.quote || ""
                            textFormat: Text.PlainText
                            color: library.palette.windowText
                            wrapMode: Text.Wrap
                            maximumLineCount: 3
                            elide: Text.ElideRight
                        }
                    }

                    ShelfButton {
                        text: qsTr("Open")
                        Accessible.name: qsTr("Open %1").arg(card.modelData.title)
                        onClicked: library.openRequested(card.modelData.source, card.modelData.article || "",
                            card.modelData.position ?? -1, library.showingHighlights ? card.modelData.id : "")
                    }

                    ShelfButton {
                        text: qsTr("Remove")
                        Accessible.name: library.showingHighlights ? qsTr("Remove highlight from %1").arg(card.modelData.title)
                            : library.showingBookmarks
                                         ? qsTr("Remove bookmark for %1").arg(card.modelData.title)
                                         : qsTr("Remove %1 from library").arg(card.modelData.title)
                        onClicked: {
                            if (library.showingHighlights)
                                library.shelf.removeHighlight(card.modelData.source, card.modelData.id)
                            else if (library.showingBookmarks)
                                library.shelf.setBookmark(card.modelData.source, card.modelData.article, "", "", false, 0)
                            else
                                library.shelf.removeArchive(card.modelData.source)
                        }
                    }
                }
            }
        }

        Loader {
            active: library.catalogueVisited
            visible: library.showingCatalog
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: CatalogView {
                catalog: library.catalog
                onOpenRequested: source => library.openRequested(source, "", -1, "")
            }
        }

        Loader {
            active: library.collectionsVisited
            visible: library.showingCollections
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: CollectionsView {
                shelf: library.shelf
                onOpenRequested: (source, article) => library.openRequested(source, article, -1, "")
            }
        }

        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: library.showingStorage && library.visible
            visible: active
            sourceComponent: StorageView {
                shelf: library.shelf
                catalog: library.catalog
                onOpenRequested: source => library.openRequested(source, "", -1, "")
            }
        }
    }
}
