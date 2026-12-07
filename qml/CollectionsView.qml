// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

ColumnLayout {
    id: view

    required property var shelf
    property string selectedId: ""
    readonly property var collection: shelf.collections.find(entry => entry.id === selectedId)
    readonly property var articles: collection ? collection.items : []
    signal openRequested(string source, string article)

    function editName(create) {
        nameDialog.creating = create
        nameField.text = create ? "" : collection.name
        nameDialog.open()
    }

    RowLayout {
        Layout.fillWidth: true
        ShelfButton {
            visible: !!view.collection
            text: qsTr("Back")
            Accessible.name: qsTr("Back to collections")
            onClicked: view.selectedId = ""
        }
        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: view.collection ? view.collection.name : qsTr("Reading collections")
            color: view.palette.windowText
            font.pixelSize: 19
            font.weight: Font.DemiBold
            textFormat: Text.PlainText
            elide: Text.ElideRight
        }
        ShelfButton {
            text: view.collection ? qsTr("Manage") : qsTr("New collection")
            primary: !view.collection
            onClicked: view.collection ? manageMenu.open() : view.editName(true)
            Controls.Menu {
                id: manageMenu
                Controls.MenuItem {
                    text: qsTr("Rename collection")
                    onTriggered: view.editName(false)
                }
                Controls.MenuItem {
                    text: qsTr("Delete collection")
                    onTriggered: deleteDialog.open()
                }
            }
        }
    }

    Text {
        Layout.fillWidth: true
        visible: view.collection ? view.articles.length === 0 : view.shelf.collections.length === 0
        text: view.collection ? qsTr("Add an article from the reader to start this collection.")
                              : qsTr("Save articles from any archive together and add your own notes.")
        color: view.palette.placeholderText
        wrapMode: Text.WordWrap
    }

    ListView {
        id: entries
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 8
        model: view.collection ? view.articles : view.shelf.collections
        reuseItems: true
        Controls.ScrollBar.vertical: ShelfScrollBar { x: entries.width - width }

        delegate: Rectangle {
            id: card
            required property var modelData
            required property int index
            width: Math.max(0, entries.width - (entries.contentHeight > entries.height ? 18 : 0))
            height: row.implicitHeight + 22
            radius: 12
            color: view.palette.base
            border.color: view.palette.mid

            RowLayout {
                id: row
                anchors.fill: parent
                anchors.margins: 11

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Text {
                        Layout.fillWidth: true
                        text: card.modelData.title || card.modelData.name || ""
                        textFormat: Text.PlainText
                        color: view.palette.windowText
                        font.pixelSize: 16
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: card.modelData.items ? qsTr("%n article(s)", "", card.modelData.items.length)
                                                   : card.modelData.archiveTitle || ""
                        textFormat: Text.PlainText
                        color: view.palette.placeholderText
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: !!card.modelData.note
                        text: card.modelData.note || ""
                        textFormat: Text.PlainText
                        color: view.palette.windowText
                        wrapMode: Text.Wrap
                        maximumLineCount: 6
                        elide: Text.ElideRight
                    }
                }
                ShelfButton {
                    text: qsTr("Open")
                    onClicked: {
                        if (view.collection)
                            view.openRequested(card.modelData.source, card.modelData.article)
                        else
                            view.selectedId = card.modelData.id
                    }
                }
                ShelfButton {
                    visible: !!view.collection
                    text: qsTr("Edit")
                    Accessible.name: qsTr("Edit collection article")
                    onClicked: itemMenu.open()
                    Controls.Menu {
                        id: itemMenu
                        Controls.MenuItem {
                            text: qsTr("Edit note")
                            onTriggered: {
                                noteDialog.articleIndex = card.index
                                noteField.text = card.modelData.note || ""
                                noteDialog.open()
                            }
                        }
                        Controls.MenuItem {
                            text: qsTr("Move up")
                            enabled: card.index > 0
                            onTriggered: view.shelf.moveCollectionItem(view.selectedId, card.index, -1)
                        }
                        Controls.MenuItem {
                            text: qsTr("Move down")
                            enabled: card.index < view.articles.length - 1
                            onTriggered: view.shelf.moveCollectionItem(view.selectedId, card.index, 1)
                        }
                        Controls.MenuItem {
                            text: qsTr("Remove article")
                            onTriggered: view.shelf.removeCollectionItem(view.selectedId, card.index)
                        }
                    }
                }
            }
        }
    }

    Controls.Dialog {
        id: nameDialog
        property bool creating: true
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 410)
        modal: true
        title: creating ? qsTr("New collection") : qsTr("Rename collection")
        standardButtons: Controls.Dialog.Save | Controls.Dialog.Cancel
        onOpened: nameField.forceActiveFocus()
        onAccepted: {
            if (creating) {
                const id = view.shelf.createCollection(nameField.text)
                if (id)
                    view.selectedId = id
            } else {
                view.shelf.renameCollection(view.selectedId, nameField.text)
            }
        }
        Controls.TextField {
            id: nameField
            width: parent.width
            maximumLength: 120
            placeholderText: qsTr("Collection name")
            Accessible.name: placeholderText
            onTextChanged: nameDialog.standardButton(Controls.Dialog.Save).enabled = text.trim().length > 0
            onAccepted: if (text.trim()) nameDialog.accept()
        }
    }

    Controls.Dialog {
        id: noteDialog
        property int articleIndex: -1
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 480)
        modal: true
        title: qsTr("Article note")
        standardButtons: Controls.Dialog.Save | Controls.Dialog.Cancel
        onOpened: noteField.forceActiveFocus()
        onAccepted: view.shelf.editCollectionItem(view.selectedId, articleIndex, noteField.text)
        Controls.ScrollView {
            width: parent.width
            height: 145
            Controls.TextArea {
                id: noteField
                placeholderText: qsTr("What do you want to remember about this article?")
                Accessible.name: qsTr("Article note")
                wrapMode: TextEdit.Wrap
            }
        }
    }

    Controls.Dialog {
        id: deleteDialog
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 410)
        modal: true
        title: qsTr("Delete this collection?")
        standardButtons: Controls.Dialog.Yes | Controls.Dialog.Cancel
        onAccepted: {
            view.shelf.removeCollection(view.selectedId)
            view.selectedId = ""
        }
        Controls.Label {
            width: parent.width
            wrapMode: Text.WordWrap
            text: qsTr("The collection and its notes will be deleted. Your archive files stay in the library.")
        }
    }
}
