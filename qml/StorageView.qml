// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

ColumnLayout {
    id: view

    required property var shelf
    required property var catalog
    property var storage: ({})
    readonly property bool downloading: catalog.downloading
    readonly property int issues: shelf.archiveDetails.filter(entry => entry.status !== "ready").length
    signal openRequested(string source)

    function refresh() {
        storage = catalog.storageDetails()
        shelf.refreshArchiveDetails(true)
    }

    Component.onCompleted: refresh()
    onDownloadingChanged: if (visible) storage = catalog.storageDetails()
    Connections {
        target: view.catalog
        enabled: view.visible
        function onPausedDownloadsChanged() { view.storage = view.catalog.storageDetails() }
    }

    ListView {
        id: archives
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 8
        model: view.shelf.archiveDetails
        reuseItems: true
        Controls.ScrollBar.vertical: ShelfScrollBar { x: archives.width - width }

        header: ColumnLayout {
            width: Math.max(0, archives.width - (archives.contentHeight > archives.height ? 18 : 0))
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Library health")
                    color: view.palette.windowText
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                }
                ShelfButton {
                    text: view.shelf.checkingArchives ? qsTr("Checking…") : qsTr("Refresh")
                    enabled: !view.shelf.checkingArchives
                    onClicked: view.refresh()
                }
            }

            Text {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                color: view.palette.windowText
                wrapMode: Text.WordWrap
                text: view.shelf.checkingArchives ? qsTr("Checking archive files…")
                    : view.shelf.archiveDetails.length === 0 ? qsTr("There are no archives in your library yet.")
                    : view.issues > 0 ? qsTr("%n archive(s) need attention", "", view.issues)
                    : qsTr("All library archives can be opened.")
            }

            Text {
                Layout.fillWidth: true
                visible: view.shelf.archiveDetails.length > 0
                text: qsTr("%1 in library files").arg(view.shelf.archiveSize)
                textFormat: Text.PlainText
                color: view.palette.placeholderText
            }

            Text {
                Layout.fillWidth: true
                visible: !!view.storage.downloadBytes
                text: qsTr("%1 in the download folder, including partial downloads").arg(view.storage.downloadBytes || "")
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                color: view.palette.placeholderText
            }

            Text {
                Layout.fillWidth: true
                visible: !!view.storage.availableBytes
                text: qsTr("%1 free on the download drive").arg(view.storage.availableBytes || "")
                textFormat: Text.PlainText
                color: view.palette.placeholderText
            }

            ShelfButton {
                visible: !!view.storage.folder && view.storage.folder.toString().length > 0
                text: qsTr("Open download folder")
                onClicked: Qt.openUrlExternally(view.storage.folder)
            }

            DownloadQueue {
                Layout.fillWidth: true
                catalog: view.catalog
                onOpenRequested: source => view.openRequested(source)
            }

            Item { height: 6 }
        }

        delegate: Rectangle {
            id: record
            required property var modelData
            readonly property bool ready: modelData.status === "ready"
            width: Math.max(0, archives.width - (archives.contentHeight > archives.height ? 18 : 0))
            height: row.implicitHeight + 22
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
                    Text {
                        Layout.fillWidth: true
                        text: record.modelData.title
                        color: view.palette.windowText
                        font.pixelSize: 16
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: record.ready ? qsTr("Available · %1").arg(record.modelData.sizeLabel)
                            : record.modelData.status === "missing" ? qsTr("File missing")
                            : record.modelData.status === "unreadable" ? qsTr("File cannot be read")
                            : qsTr("Invalid ZIM file")
                        color: record.ready ? view.palette.placeholderText : "#a43b25"
                        textFormat: Text.PlainText
                        wrapMode: Text.WordWrap
                    }
                    Text {
                        Layout.fillWidth: true
                        text: record.modelData.location || record.modelData.source
                        color: view.palette.placeholderText
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                    }
                }
                ShelfButton {
                    text: record.ready ? qsTr("Open") : qsTr("Remove entry")
                    onClicked: {
                        if (record.ready)
                            view.openRequested(record.modelData.source)
                        else
                            view.shelf.removeArchive(record.modelData.source)
                    }
                }
            }
        }
    }
}
