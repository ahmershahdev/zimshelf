// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

ColumnLayout {
    id: queue
    required property var catalog
    signal openRequested(string source)

    visible: catalog.downloading || catalog.pausedDownloads.length > 0
          || catalog.downloadError.length > 0 || catalog.savedArchive.toString().length > 0
    spacing: 8

    RowLayout {
        Layout.fillWidth: true
        visible: queue.catalog.downloading || queue.catalog.downloadError.length > 0
                 || queue.catalog.savedArchive.toString().length > 0

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0

            Text {
                Layout.fillWidth: true
                text: queue.catalog.downloadError || (queue.catalog.downloading
                    ? qsTr("Downloading %1").arg(queue.catalog.downloadTitle)
                    : qsTr("Saved %1 to your library").arg(queue.catalog.downloadTitle))
                textFormat: Text.PlainText
                color: queue.palette.windowText
                wrapMode: Text.WordWrap
            }

            Text {
                visible: queue.catalog.downloading
                text: queue.catalog.transferProgress
                color: queue.palette.placeholderText
            }

            Controls.ProgressBar {
                Layout.fillWidth: true
                visible: queue.catalog.downloading
                indeterminate: queue.catalog.progress < 0
                value: Math.max(0, queue.catalog.progress)
                Accessible.name: qsTr("Archive download progress")
            }
        }

        ShelfButton {
            visible: queue.catalog.downloading
            text: qsTr("Pause")
            onClicked: queue.catalog.cancelDownload()
        }

        ShelfButton {
            visible: queue.catalog.savedArchive.toString().length > 0
            text: qsTr("Open")
            primary: true
            Accessible.name: qsTr("Open downloaded archive")
            onClicked: queue.openRequested(queue.catalog.savedArchive.toString())
        }
    }

    Text {
        visible: queue.catalog.pausedDownloads.length > 0
        text: qsTr("Unfinished downloads")
        color: queue.palette.windowText
        font.weight: Font.DemiBold
    }

    Repeater {
        model: queue.catalog.pausedDownloads
        delegate: RowLayout {
            id: unfinished
            required property var modelData
            Layout.fillWidth: true

            Text {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: qsTr("%1 · %2 saved").arg(unfinished.modelData.title).arg(unfinished.modelData.progressLabel)
                textFormat: Text.PlainText
                color: queue.palette.windowText
                elide: Text.ElideRight
            }
            ShelfButton {
                text: qsTr("Resume")
                enabled: !queue.catalog.downloading
                onClicked: queue.catalog.download(unfinished.modelData.url)
            }
            ShelfButton {
                text: qsTr("Discard")
                Accessible.name: qsTr("Discard unfinished download of %1").arg(unfinished.modelData.title)
                onClicked: {
                    discard.url = unfinished.modelData.url
                    discard.open()
                }
            }
        }
    }

    Controls.Dialog {
        id: discard
        property url url
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 395)
        title: qsTr("Discard this unfinished download?")
        standardButtons: Controls.Dialog.Yes | Controls.Dialog.Cancel
        modal: true
        onAccepted: queue.catalog.discardDownload(url)
        Controls.Label {
            width: parent.width
            text: qsTr("ZimShelf will delete the downloaded portion and free that space.")
            wrapMode: Text.WordWrap
        }
    }
}
