// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtWebEngine
import org.kde.kirigami as Kirigami

Controls.ApplicationWindow {
    id: window

    required property var archive
    required property var catalog
    required property var shelf
    readonly property bool hasArchive: archive.sourceKey.length > 0
    readonly property bool compact: width < 760
    property bool showSearch: false
    property bool showLibrary: !hasArchive && (shelf.archives.length > 0 || shelf.bookmarks.length > 0)
    property string pendingArticle: ""
    readonly property string displayedArticle: hasArchive ? archive.articleReference(reader.url) : ""
    readonly property bool pageBookmarked: shelf.bookmarks.some(bookmark =>
        bookmark.source === archive.sourceKey && bookmark.article === displayedArticle)
    property string submittedQuery: ""
    property string articleError: ""
    property bool resetReaderHistory: false
    readonly property color ink: "#f6f0e2"
    readonly property color muted: "#b7c2b5"
    readonly property color accent: "#e8c588"
    readonly property color surface: "#1b2821"
    readonly property color rule: "#3a493e"

    title: hasArchive ? qsTr("%1 · ZimShelf").arg(archive.title) : "ZimShelf"
    width: 1180
    height: 780
    minimumWidth: 320
    minimumHeight: 400
    visible: true
    color: "#101a15"
    palette.window: color
    palette.windowText: ink
    palette.base: surface
    palette.alternateBase: "#26352c"
    palette.button: "#27362c"
    palette.buttonText: ink
    palette.light: "#344337"
    palette.mid: rule
    palette.dark: "#0e1712"
    palette.text: ink
    palette.placeholderText: muted
    palette.highlight: accent
    palette.highlightedText: "#172019"

    function focusSearch() {
        if (!hasArchive)
            return
        showLibrary = false
        showSearch = true
        query.forceActiveFocus()
        query.selectAll()
    }

    function openArticle(url) {
        articleError = ""
        showLibrary = false
        reader.url = url
        if (compact)
            showSearch = false
        reader.forceActiveFocus()
    }

    function openArchive(source, article = "") {
        if (article && source === archive.sourceKey) {
            const url = archive.articleUrl(article)
            openArticle(url.toString().length > 0 ? url : archive.home)
            return
        }

        pendingArticle = article
        archive.open(source)
        pendingArticle = ""
    }

    function submitSearch() {
        submittedQuery = query.text.trim()
        archive.search(submittedQuery)
    }

    Connections {
        target: window.archive

        function onArchiveChanged() {
            query.clear()
            window.submittedQuery = ""
            window.resetReaderHistory = true
            const article = window.archive.articleUrl(window.pendingArticle)
            window.openArticle(article.toString().length > 0 ? article : window.archive.home)
        }
    }

    FileDialog {
        id: filePicker
        title: qsTr("Open a ZIM archive")
        nameFilters: [qsTr("ZIM archives (*.zim)"), qsTr("All files (*)")]
        onAccepted: window.openArchive(selectedFile)
    }

    Shortcut { sequence: StandardKey.Open; onActivated: filePicker.open() }
    Shortcut { sequence: StandardKey.Find; onActivated: window.focusSearch() }

    component ShelfLabel: Text {
        color: window.muted
        font.pixelSize: 14
        textFormat: Text.PlainText
    }

    component SectionLabel: ShelfLabel {
        color: window.accent
        font.pixelSize: 12
        font.weight: Font.DemiBold
        font.letterSpacing: 1.8
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 68
            color: "#15211a"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: window.compact ? 12 : 32
                anchors.rightMargin: anchors.leftMargin
                spacing: window.compact ? 6 : 12

                Image {
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    source: "qrc:/assets/zimshelf-logo.png"
                    sourceSize.width: 96
                    fillMode: Image.PreserveAspectFit
                }

                ShelfLabel {
                    text: "ZimShelf"
                    color: window.ink
                    font.pixelSize: window.compact ? 17 : 20
                    font.weight: Font.DemiBold
                }

                Item { Layout.fillWidth: true }

                ShelfButton {
                    text: window.showLibrary ? (window.hasArchive ? qsTr("Reader") : qsTr("Home")) : qsTr("Library")
                    onClicked: {
                        window.showLibrary = !window.showLibrary
                        if (!window.showLibrary && window.hasArchive)
                            reader.forceActiveFocus()
                    }
                }

                ShelfButton {
                    visible: window.hasArchive && !window.showLibrary
                    text: window.compact && window.showSearch ? qsTr("Reader") : qsTr("Search")
                    onClicked: {
                        if (window.compact && window.showSearch) {
                            window.showSearch = false
                            reader.forceActiveFocus()
                        } else {
                            window.focusSearch()
                        }
                    }
                }

                ShelfButton {
                    visible: !window.hasArchive || !window.compact || window.showLibrary
                    text: window.compact ? qsTr("Open") : qsTr("Open archive")
                    Accessible.name: qsTr("Open archive")
                    onClicked: filePicker.open()
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: window.rule
            }
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: text.length > 0
            type: Kirigami.MessageType.Error
            text: window.archive.error || window.shelf.error
        }

        LibraryView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: window.showLibrary
            catalog: window.catalog
            shelf: window.shelf
            onImportRequested: filePicker.open()
            onOpenRequested: (source, article) => window.openArchive(source, article)
        }

        Flickable {
            id: welcome

            visible: !window.hasArchive && !window.showLibrary
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: Math.max(height, welcomeLayout.implicitHeight + 52)
            boundsBehavior: Flickable.StopAtBounds
            Controls.ScrollBar.vertical: ShelfScrollBar { x: welcome.width - width }

            Item {
                width: welcome.contentWidth
                height: welcome.contentHeight

                Item {
                    id: welcomeLayout
                    anchors.centerIn: parent
                    width: Math.min(parent.width - (window.compact ? 32 : 80), 1056)
                    implicitHeight: welcomeCard.implicitHeight
                    height: implicitHeight

                    Rectangle {
                        id: welcomeCard
                        anchors.fill: parent
                        implicitHeight: hero.implicitHeight + (window.compact ? 44 : 72)
                        radius: 20
                        border.color: window.rule
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0; color: "#1a2a21" }
                            GradientStop { position: 1; color: "#293c30" }
                        }

                        GridLayout {
                            id: hero
                            anchors.centerIn: parent
                            width: parent.width - (window.compact ? 40 : 72)
                            columns: window.compact ? 1 : 2
                            columnSpacing: 28
                            rowSpacing: 12

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                Layout.preferredWidth: 485
                                spacing: 16

                                SectionLabel {
                                    text: qsTr("OFFLINE ZIM READER")
                                }

                                ShelfLabel {
                                    Layout.fillWidth: true
                                    text: qsTr("Your offline\nlibrary.")
                                    color: window.ink
                                    font.family: "serif"
                                    font.pixelSize: window.compact ? 42 : 70
                                    lineHeight: 0.94
                                    wrapMode: Text.Wrap
                                }

                                ShelfLabel {
                                    Layout.fillWidth: true
                                    text: qsTr("Open a ZIM archive to browse and search its articles without an internet connection.")
                                    font.pixelSize: 16
                                    lineHeight: 1.25
                                    wrapMode: Text.WordWrap
                                }

                                ShelfButton {
                                    Layout.topMargin: 5
                                    primary: true
                                    text: qsTr("Choose a ZIM file")
                                    onClicked: filePicker.open()
                                }
                            }

                            ShelfArtwork {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 388
                                Layout.preferredHeight: window.compact ? 185 : 345
                            }
                        }
                    }

                }
            }
        }

        RowLayout {
            visible: window.hasArchive && !window.showLibrary
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                visible: !window.compact || window.showSearch
                Layout.fillWidth: window.compact
                Layout.fillHeight: true
                Layout.preferredWidth: 310
                color: window.surface

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 12

                    SectionLabel { text: qsTr("CURRENT ARCHIVE") }

                    ShelfLabel {
                        Layout.fillWidth: true
                        color: window.ink
                        text: window.archive.title
                        font.pixelSize: 23
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                        maximumLineCount: 3
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 1
                        color: window.rule
                    }

                    SectionLabel { text: qsTr("FIND AN ARTICLE") }

                    Controls.TextField {
                        id: query
                        Layout.fillWidth: true
                        implicitHeight: 46
                        leftPadding: 12
                        rightPadding: 12
                        color: window.ink
                        placeholderTextColor: window.muted
                        selectionColor: window.accent
                        selectedTextColor: "#172019"
                        placeholderText: window.archive.hasFullText ? qsTr("Search articles") : qsTr("Search titles")
                        Accessible.name: placeholderText
                        selectByMouse: true
                        maximumLength: 300
                        inputMethodHints: Qt.ImhNoAutoUppercase
                        background: Rectangle {
                            radius: 8
                            color: "#111d16"
                            border.width: query.activeFocus ? 2 : 1
                            border.color: query.activeFocus ? window.accent : "#58665a"
                        }
                        onAccepted: window.submitSearch()
                        onTextEdited: {
                            if (!text.trim() && window.submittedQuery.length > 0)
                                window.submitSearch()
                        }
                    }

                    ShelfButton {
                        Layout.fillWidth: true
                        primary: true
                        text: qsTr("Search archive")
                        enabled: query.text.trim().length > 0
                        onClicked: window.submitSearch()
                    }

                    ShelfLabel {
                        Layout.fillWidth: true
                        visible: window.submittedQuery.length > 0
                        wrapMode: Text.Wrap
                        text: {
                            if (window.archive.searching)
                                return qsTr("Searching…")
                            if (window.archive.error.length > 0)
                                return ""
                            const count = window.archive.results.length
                            return count === 0
                                ? qsTr("No matches for “%1”").arg(window.submittedQuery)
                                : qsTr("%n result(s)", "", count)
                        }
                    }

                    ListView {
                        id: results
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 5
                        model: window.archive.results
                        activeFocusOnTab: count > 0
                        keyNavigationEnabled: true
                        Controls.ScrollBar.vertical: ShelfScrollBar { x: results.width - width }

                        onModelChanged: currentIndex = count > 0 ? 0 : -1
                        Keys.onReturnPressed: {
                            if (currentIndex >= 0)
                                window.openArticle(model[currentIndex].url)
                        }

                        delegate: ShelfButton {
                            required property var modelData
                            width: Math.max(0, results.width - 18)
                            text: modelData.title
                            labelAlignment: Text.AlignLeft
                            current: results.activeFocus && ListView.isCurrentItem
                            Controls.ToolTip.visible: hovered && labelTruncated
                            Controls.ToolTip.text: text
                            onClicked: window.openArticle(modelData.url)
                        }
                    }
                }
            }

            ColumnLayout {
                visible: !window.compact || !window.showSearch
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: toolbar.implicitHeight + 16
                    color: "#223128"

                    GridLayout {
                        id: toolbar
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 8
                        anchors.bottomMargin: 8
                        columns: window.width < 430 ? 2 : 5
                        columnSpacing: 7
                        rowSpacing: 7

                        ShelfButton {
                            text: qsTr("Back")
                            enabled: reader.canGoBack
                            onClicked: reader.goBack()
                        }
                        ShelfButton {
                            text: qsTr("Forward")
                            enabled: reader.canGoForward
                            onClicked: reader.goForward()
                        }
                        ShelfButton {
                            text: qsTr("Start page")
                            onClicked: window.openArticle(window.archive.home)
                        }
                        ShelfButton {
                            text: window.pageBookmarked ? qsTr("Saved") : qsTr("Save page")
                            Accessible.name: window.pageBookmarked ? qsTr("Remove bookmark") : qsTr("Save bookmark")
                            primary: window.pageBookmarked
                            enabled: window.displayedArticle.length > 0 && !reader.loading && window.articleError.length === 0
                            onClicked: window.shelf.setBookmark(window.archive.source, window.displayedArticle,
                                                              reader.title || window.archive.title,
                                                              window.archive.title, !window.pageBookmarked)
                        }
                        Item {
                            visible: toolbar.columns === 5
                            Layout.fillWidth: true
                        }
                    }
                }

                Kirigami.InlineMessage {
                    Layout.fillWidth: true
                    visible: window.articleError.length > 0
                    type: Kirigami.MessageType.Warning
                    text: window.articleError
                }

                WebEngineView {
                    id: reader
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    backgroundColor: "#fbf8f0"
                    url: window.hasArchive ? window.archive.home : "about:blank"
                    settings.javascriptEnabled: false
                    settings.localContentCanAccessRemoteUrls: false
                    settings.localContentCanAccessFileUrls: false
                    settings.javascriptCanOpenWindows: false
                    settings.errorPageEnabled: false
                    settings.focusOnNavigationEnabled: false

                    onNavigationRequested: function (request) {
                        if (window.archive.owns(request.url) || request.url.toString() === "about:blank")
                            return
                        request.action = WebEngineNavigationRequest.IgnoreRequest
                        if (request.isMainFrame)
                            window.articleError = qsTr("This link points outside the open archive.")
                    }

                    onLoadingChanged: function (load) {
                        if (load.status === WebEngineView.LoadStartedStatus)
                            window.articleError = ""
                        if (window.resetReaderHistory && window.archive.owns(load.url)
                                && (load.status === WebEngineView.LoadSucceededStatus
                                    || load.status === WebEngineView.LoadFailedStatus)) {
                            history.clear()
                            window.resetReaderHistory = false
                        }
                        if (load.status === WebEngineView.LoadFailedStatus)
                            window.articleError = load.url.toString() === window.archive.home.toString()
                                ? qsTr("The start page could not be loaded. Try searching the archive.")
                                : qsTr("This article could not be loaded.")
                    }
                }
            }
        }
    }
}
