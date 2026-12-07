// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

ColumnLayout {
    id: view

    required property var catalog
    property bool started: false

    signal openRequested(string source)

    function search() {
        results.positionViewAtBeginning()
        catalog.search(query.text)
    }

    function startIfVisible() {
        if (visible && !started && results) {
            started = true
            search()
        }
    }

    Component.onCompleted: startIfVisible()
    onVisibleChanged: startIfVisible()

    spacing: 10

    RowLayout {
        Layout.fillWidth: true

        Controls.TextField {
            id: query

            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredHeight: 44
            placeholderText: qsTr("Search the Kiwix catalogue")
            maximumLength: 300
            Accessible.name: placeholderText
            onAccepted: view.search()
        }

        ShelfButton {
            text: qsTr("Search")
            primary: true
            onClicked: view.search()
        }
    }

    Text {
        Layout.fillWidth: true
        visible: text.length > 0
        text: view.catalog.loading ? qsTr("Loading catalogue…")
             : view.catalog.catalogError || (view.started && view.catalog.entries.length === 0
                 ? qsTr("No downloadable archives found.") : "")
        textFormat: Text.PlainText
        color: view.palette.placeholderText
        wrapMode: Text.WordWrap
    }


    ListView {
        id: results

        Layout.fillWidth: true
        Layout.fillHeight: true
        model: view.catalog.entries
        clip: true
        spacing: 8
        Controls.ScrollBar.vertical: ShelfScrollBar { x: results.width - width }
        header: DownloadQueue {
            width: Math.max(0, results.width - (results.contentHeight > results.height ? 18 : 0))
            catalog: view.catalog
            onOpenRequested: source => view.openRequested(source)
        }

        delegate: Rectangle {
            id: card

            required property var modelData
            width: Math.max(0, results.width - (results.contentHeight > results.height ? 18 : 0))
            height: Math.max(74, row.implicitHeight + 22)
            color: view.palette.base
            border.color: view.palette.mid
            radius: 12

            RowLayout {
                id: row
                anchors.fill: parent
                anchors.margins: 11

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 4

                    Text {
                        Layout.fillWidth: true
                        text: card.modelData.title
                        textFormat: Text.PlainText
                        color: view.palette.windowText
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        text: card.modelData.summary
                        textFormat: Text.PlainText
                        color: view.palette.placeholderText
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        text: [card.modelData.language, card.modelData.date, card.modelData.sizeLabel]
                            .filter(value => value.length > 0).join(" · ")
                        textFormat: Text.PlainText
                        color: view.palette.placeholderText
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                }

                ShelfButton {
                    text: qsTr("Download")
                    enabled: !view.catalog.downloading
                    Accessible.name: qsTr("Download %1").arg(card.modelData.title)
                    onClicked: view.catalog.download(card.modelData.url)
                }
            }
        }
    }

    ShelfButton {
        visible: view.catalog.hasMore
        enabled: !view.catalog.loading
        text: qsTr("Load more")
        onClicked: view.catalog.loadMore()
    }
}
