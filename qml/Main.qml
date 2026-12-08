// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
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
    property bool librarySearch: false
    property bool showLibrary: !hasArchive && (shelf.archives.length > 0 || shelf.bookmarks.length > 0)
    property string pendingArticle: ""
    property real pendingOffset: -1
    property string focusedHighlight: ""
    readonly property var reader: readerLoader.item
    readonly property string displayedArticle: hasArchive && reader ? archive.articleReference(reader.url) : ""
    readonly property bool pageBookmarked: shelf.bookmarks.some(bookmark =>
        bookmark.source === archive.sourceKey && bookmark.article === displayedArticle)
    readonly property bool canSaveArticle: displayedArticle.length > 0 && !reader.loading && !articleError
    property string submittedQuery: ""
    property string archiveFilter: ""
    property string languageFilter: ""
    readonly property bool filteredSearch: librarySearch && (!!archiveFilter || !!languageFilter)
    property string articleError: ""
    property string notice: ""
    property bool resetReaderHistory: false
    property url readingSource
    property string readingArticle: ""
    property real readingOffset: 0
    property string resumeUrl: ""
    property real resumeOffset: 0
    property bool restoringPosition: false
    property bool samplingPosition: false
    readonly property color ink: "#20273a"
    readonly property color muted: "#57647b"
    readonly property color accent: "#5141ad"
    readonly property color surface: "#f2f3f8"
    readonly property color rule: "#dce0ec"
    readonly property color panel: "#ffffff"

    title: hasArchive ? qsTr("%1 · ZimShelf").arg(archive.title) : "ZimShelf"
    width: 1180
    height: 780
    minimumWidth: 320
    minimumHeight: 400
    visibility: Window.Maximized
    color: "#f7f8fc"
    font.family: "sans-serif"
    palette.window: color
    palette.windowText: ink
    palette.base: panel
    palette.alternateBase: surface
    palette.button: "#eeebfd"
    palette.buttonText: ink
    palette.light: "#e3deff"
    palette.mid: rule
    palette.dark: "#392b89"
    palette.text: ink
    palette.placeholderText: muted
    palette.highlight: accent
    palette.highlightedText: "#ffffff"

    function focusSearch(acrossLibrary = librarySearch || !hasArchive) {
        if (!hasArchive && shelf.archives.length === 0)
            return
        setSearchScope(acrossLibrary)
        showLibrary = false
        showSearch = true
        query.forceActiveFocus()
        query.selectAll()
    }

    function setSearchScope(acrossLibrary) {
        if (librarySearch === acrossLibrary)
            return
        librarySearch = acrossLibrary
        submitSearch()
    }

    function openSearchResult(result) {
        if (librarySearch)
            openArchive(result.source, result.article)
        else
            openArticle(result.url)
    }

    function openArticle(url) {
        saveReadingPosition()
        articleError = ""
        notice = ""
        showLibrary = false
        reader.url = url
        if (compact)
            showSearch = false
        reader.forceActiveFocus()
    }

    function openArchive(source, article = "", offset = -1, highlight = "") {
        saveReadingPosition()
        focusedHighlight = highlight
        if (source.toString() === archive.sourceKey) {
            openArchivePage(article, offset)
            return
        }

        pendingArticle = article
        pendingOffset = offset
        if (!archive.open(source))
            focusedHighlight = ""
        pendingArticle = ""
        pendingOffset = -1
    }

    function openArchivePage(article = "", offset = -1) {
        readerLoader.active = true
        if (!reader)
            return
        const checkpoint = article ? {} : shelf.readingPosition(archive.source)
        const target = archive.articleUrl(article || checkpoint.article || "")
        const validTarget = target.toString().length > 0
        resumeUrl = validTarget && ((!article && typeof checkpoint.position === "number") || offset >= 0)
            ? target.toString() : ""
        resumeOffset = offset >= 0 ? offset : Math.max(0, Math.min(1, checkpoint.position || 0))
        const currentUrl = reader.url.toString()
        const sameDocument = target.toString().split("#")[0] === currentUrl.split("#")[0]
        if (validTarget && readingArticle.length > 0 && (target.toString() === currentUrl || (focusedHighlight && sameDocument))) {
            resumeUrl = ""
            openArticle(reader.url)
            if (offset >= 0) {
                readingOffset = offset
                restoringPosition = true
                readingRestore.restart()
            }
            applyHighlights()
            return
        }
        openArticle(validTarget ? target : archive.home)
    }

    function saveReadingPosition() {
        readingTimer.stop()
        if (readingArticle.length > 0)
            shelf.saveReadingPosition(readingSource, readingArticle, readingOffset)
    }

    function trackReadingPosition() {
        if (!reader || reader.loading || restoringPosition || samplingPosition || readingArticle.length === 0)
            return
        const current = archive.articleReference(reader.url)
        if (current.split("#")[0] !== readingArticle.split("#")[0])
            return

        const source = readingSource.toString()
        samplingPosition = true
        reader.runJavaScript(`(() => {
            const page = document.scrollingElement;
            if (!page) return null;
            const range = page.scrollHeight - page.clientHeight;
            return range > 0 ? Math.max(0, Math.min(1, page.scrollTop / range)) : 0;
        })()`, WebEngineScript.ApplicationWorld, function (position) {
            window.samplingPosition = false
            if (typeof position !== "number" || reader.loading || window.restoringPosition
                    || window.readingSource.toString() !== source || window.archive.articleReference(reader.url) !== current)
                return
            if (window.readingArticle !== current || Math.abs(window.readingOffset - position) > 0.001) {
                window.readingArticle = current
                window.readingOffset = position
                readingTimer.restart()
            }
        })
    }

    function startReading(url) {
        readingSource = archive.source
        readingArticle = archive.articleReference(reader.url) || archive.articleReference(url)
        readingOffset = 0
        restoringPosition = resumeUrl.length > 0
            && reader.url.toString().split("#")[0] === resumeUrl.split("#")[0]
        resumeUrl = ""
        if (restoringPosition) {
            readingOffset = resumeOffset
            readingRestore.restart()
        } else {
            readingTimer.restart()
            trackReadingPosition()
        }
    }

    function restoreReadingPosition() {
        if (!restoringPosition || reader.loading)
            return

        const position = readingOffset
        const article = readingArticle
        const source = readingSource.toString()
        reader.runJavaScript(`(() => {
            const page = document.scrollingElement;
            if (!page) return false;
            page.scrollTop = (page.scrollHeight - page.clientHeight) * ${position};
            return ${position} === 0 || page.scrollHeight > page.clientHeight;
        })()`, WebEngineScript.ApplicationWorld, function (result) {
            if (result && window.readingSource.toString() === source && window.readingArticle === article) {
                window.restoringPosition = false
                readingTimer.restart()
            }
        })
    }

    function applyHighlights() {
        if (!displayedArticle || articleError)
            return
        const source = archive.sourceKey
        const article = displayedArticle.split("#")[0]
        const focus = focusedHighlight
        focusedHighlight = ""
        const marks = shelf.highlights.filter(mark => mark.source === source && mark.article === article)
        if (!marks.length && !focus) {
            reader.runJavaScript('globalThis.zimShelf?.showHighlights([], "")', WebEngineScript.ApplicationWorld)
            return
        }
        reader.runJavaScript(`if (typeof zimShelf === "undefined") { ${archive.readerScript} }
            zimShelf.showHighlights(${JSON.stringify(marks)}, ${JSON.stringify(focus)})`,
            WebEngineScript.ApplicationWorld, function (found) {
                if (focus && !found && window.archive.sourceKey === source && window.displayedArticle.split("#")[0] === article)
                    window.notice = qsTr("This highlight could not be located in the current article.")
            })
    }

    function highlightSelection() {
        if (!canSaveArticle)
            return
        const source = archive.sourceKey
        const article = displayedArticle.split("#")[0]
        const title = reader.title || archive.title
        const archiveTitle = archive.title
        reader.runJavaScript(`if (typeof zimShelf === "undefined") { ${archive.readerScript} }
            zimShelf.selectionAnchor()`, WebEngineScript.ApplicationWorld, function (anchor) {
                if (window.archive.sourceKey !== source || window.displayedArticle.split("#")[0] !== article)
                    return
                if (!anchor) {
                    window.notice = qsTr("Select up to 4,000 characters in the article to highlight.")
                    return
                }
                window.notice = ""
                window.shelf.addHighlight(source, article, title, archiveTitle, anchor)
                reader.runJavaScript("window.getSelection()?.removeAllRanges()", WebEngineScript.ApplicationWorld)
            })
    }

    function toggleBookmark() {
        const source = archive.sourceKey
        const article = displayedArticle
        if (pageBookmarked) {
            shelf.setBookmark(source, article, "", "", false, 0)
            return
        }
        reader.runJavaScript(`(() => {
            const page = document.scrollingElement;
            const range = page ? page.scrollHeight - page.clientHeight : 0;
            return range > 0 ? page.scrollTop / range : 0;
        })()`, WebEngineScript.ApplicationWorld, function (position) {
            if (window.archive.sourceKey === source && window.displayedArticle === article && typeof position === "number")
                window.shelf.setBookmark(source, article, reader.title || window.archive.title,
                                         window.archive.title, true, position)
        })
    }

    function applyReaderPreferences() {
        if (!reader || !archive.owns(reader.url))
            return
        const fontSize = shelf.readerFontSize
        const lineSpacing = shelf.readerLineSpacing
        const dark = shelf.darkReader
        reader.runJavaScript(`(() => {
            const page = document.documentElement;
            if (!page) return;
            page.toggleAttribute("data-zimshelf-dark", ${dark});
            page.toggleAttribute("data-zimshelf-typography", ${fontSize !== 17 || lineSpacing !== 160});
            page.style.setProperty("--zimshelf-font-size", "${fontSize}px");
            page.style.setProperty("--zimshelf-line-spacing", "${lineSpacing / 100}");
        })()`, WebEngineScript.ApplicationWorld)
    }

    Connections {
        target: window.shelf
        function onReaderPreferencesChanged() { window.applyReaderPreferences() }
        function onHighlightsChanged() { window.applyHighlights() }
    }

    Component.onCompleted: {
        if (hasArchive) {
            resetReaderHistory = true
            openArchivePage()
        }
    }
    onClosing: saveReadingPosition()

    Timer {
        id: readingTimer
        interval: 350
        onTriggered: window.saveReadingPosition()
    }

    Timer {
        id: readingRestore
        interval: 220
        onTriggered: window.restoreReadingPosition()
    }

    Timer {
        interval: window.active ? 500 : 2500
        repeat: true
        running: window.visible && !!window.reader && window.reader.visible
                 && !window.reader.loading && !window.restoringPosition
                 && window.readingArticle.length > 0
        onTriggered: window.trackReadingPosition()
    }

    function submitSearch() {
        submittedQuery = query.text.trim()
        if (!librarySearch) {
            archive.search(submittedQuery)
            return
        }
        let targets = shelf.archives
        if (languageFilter)
            targets = shelf.archiveDetails.filter(entry => entry.languageCodes.indexOf(languageFilter) >= 0)
        if (archiveFilter)
            targets = targets.filter(entry => entry.source === archiveFilter)
        archive.searchLibrary(submittedQuery, targets)
    }

    Connections {
        target: window.archive

        function onArchiveChanged() {
            if (!window.librarySearch) {
                query.clear()
                window.submittedQuery = ""
            }
            window.resetReaderHistory = true
            window.openArchivePage(window.pendingArticle, window.pendingOffset)
        }
    }

    FileDialog {
        id: filePicker
        title: qsTr("Open a ZIM archive")
        nameFilters: [qsTr("ZIM archives (*.zim)"), qsTr("All files (*)")]
        onAccepted: window.openArchive(selectedFile)
    }

    Controls.Dialog {
        id: filterDialog
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 425)
        modal: true
        title: qsTr("Search filters")
        standardButtons: Controls.Dialog.Apply | Controls.Dialog.Cancel
        onAboutToShow: {
            window.shelf.refreshArchiveDetails()
            archiveChoice.currentIndex = Math.max(0, archiveChoice.indexOfValue(window.archiveFilter))
            languageChoice.currentIndex = Math.max(0, languageChoice.indexOfValue(window.languageFilter))
        }
        onApplied: {
            window.archiveFilter = archiveChoice.currentValue || ""
            window.languageFilter = languageChoice.currentValue || ""
            window.submitSearch()
            close()
        }

        ColumnLayout {
            width: parent.width
            Controls.Label { text: qsTr("Archive") }
            Controls.ComboBox {
                id: archiveChoice
                Layout.fillWidth: true
                model: [{ title: qsTr("Any archive"), source: "" }].concat(Array.from(window.shelf.archives))
                textRole: "title"
                valueRole: "source"
                Accessible.name: qsTr("Archive")
            }
            Controls.Label { text: qsTr("Archive language") }
            Controls.ComboBox {
                id: languageChoice
                Layout.fillWidth: true
                model: [{ name: qsTr("Any language"), code: "" }].concat(Array.from(window.shelf.archiveLanguages))
                textRole: "name"
                valueRole: "code"
                Accessible.name: qsTr("Archive language")
                enabled: !window.shelf.checkingArchives
            }
            Controls.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: window.shelf.checkingArchives ? qsTr("Checking archive languages…")
                    : window.shelf.archiveLanguages.length === 0 ? qsTr("The saved archives have no language metadata.") : ""
                visible: text.length > 0
            }
            ShelfButton {
                visible: archiveChoice.currentIndex > 0 || languageChoice.currentIndex > 0
                text: qsTr("Clear filters")
                onClicked: {
                    archiveChoice.currentIndex = 0
                    languageChoice.currentIndex = 0
                }
            }
        }
    }

    Controls.Dialog {
        id: collectionPicker
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 420)
        modal: true
        title: qsTr("Add to collection")
        standardButtons: Controls.Dialog.Save | Controls.Dialog.Cancel
        onOpened: {
            collectionName.clear()
            collectionChoice.currentIndex = window.shelf.collections.length > 0 ? 0 : -1
        }
        onAccepted: {
            const name = collectionName.text.trim()
            const id = name ? window.shelf.createCollection(name) : collectionChoice.currentValue
            if (id)
                window.shelf.addToCollection(id, window.archive.source, window.displayedArticle,
                                             reader.title || window.archive.title, window.archive.title)
        }

        ColumnLayout {
            width: parent.width
            Controls.ComboBox {
                id: collectionChoice
                Layout.fillWidth: true
                visible: count > 0
                model: window.shelf.collections
                textRole: "name"
                valueRole: "id"
                Accessible.name: qsTr("Existing collection")
            }
            Controls.TextField {
                id: collectionName
                Layout.fillWidth: true
                placeholderText: qsTr("Or enter a new collection name")
                Accessible.name: qsTr("New collection name")
                maximumLength: 120
            }
            Controls.Label {
                visible: collectionChoice.count === 0 && !collectionName.text.trim()
                Layout.fillWidth: true
                text: qsTr("Enter a name to create your first collection.")
                wrapMode: Text.WordWrap
            }
        }

        Binding {
            target: collectionPicker.standardButton(Controls.Dialog.Save)
            property: "enabled"
            value: collectionChoice.currentIndex >= 0 || collectionName.text.trim().length > 0
        }
    }

    Controls.Dialog {
        id: readerSettings
        anchors.centerIn: parent
        width: Math.min(window.width - 32, 390)
        modal: true
        title: qsTr("Reader settings")
        standardButtons: Controls.Dialog.Close

        contentItem: ColumnLayout {
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                ShelfLabel { Layout.fillWidth: true; text: qsTr("Text size (px)") }
                Controls.SpinBox {
                    from: 14
                    to: 28
                    value: window.shelf.readerFontSize
                    Accessible.name: qsTr("Text size in pixels")
                    onValueModified: window.shelf.setReaderPreferences(value, window.shelf.readerLineSpacing, window.shelf.darkReader)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                ShelfLabel { Layout.fillWidth: true; text: qsTr("Line spacing (%)") }
                Controls.SpinBox {
                    from: 130
                    to: 210
                    stepSize: 10
                    value: window.shelf.readerLineSpacing
                    Accessible.name: qsTr("Line spacing percentage")
                    onValueModified: window.shelf.setReaderPreferences(window.shelf.readerFontSize, value, window.shelf.darkReader)
                }
            }

            Controls.Switch {
                text: qsTr("Dark pages")
                checked: window.shelf.darkReader
                onToggled: window.shelf.setReaderPreferences(window.shelf.readerFontSize, window.shelf.readerLineSpacing, checked)
            }

            ShelfButton {
                text: qsTr("Restore defaults")
                onClicked: window.shelf.setReaderPreferences(17, 160, false)
            }
        }
    }

    Controls.Dialog {
        id: aboutDialog
        anchors.centerIn: parent
        width: Math.min(parent.width - 24, 400)
        title: qsTr("About ZimShelf")
        modal: true
        standardButtons: Controls.Dialog.Close

        contentItem: ColumnLayout {
            spacing: 10

            ShelfLabel {
                Layout.fillWidth: true
                text: qsTr("Version %1").arg(Qt.application.version)
            }

            ShelfLabel {
                Layout.fillWidth: true
                text: qsTr("Maintained by Syed Ahmer Shah")
                wrapMode: Text.WordWrap
            }

            ShelfButton {
                text: "ahmershah.dev"
                Accessible.name: qsTr("Maintainer website, %1").arg(text)
                onClicked: Qt.openUrlExternally("https://ahmershah.dev/")
            }

            ShelfButton {
                text: "support@ahmershah.dev"
                Accessible.name: qsTr("Email support, %1").arg(text)
                onClicked: Qt.openUrlExternally("mailto:support@ahmershah.dev")
            }
        }
    }

    Shortcut { sequence: "F1"; onActivated: aboutDialog.open() }
    Shortcut { sequence: StandardKey.Open; onActivated: filePicker.open() }
    Shortcut { sequence: StandardKey.Find; onActivated: window.focusSearch() }
    Shortcut { sequence: StandardKey.Quit; onActivated: window.close() }
    Shortcut {
        sequence: "Ctrl+D"
        enabled: window.canSaveArticle && window.reader.visible
        onActivated: window.toggleBookmark()
    }
    Shortcut {
        sequence: "Ctrl+Shift+H"
        enabled: window.canSaveArticle && window.reader.visible
        onActivated: window.highlightSelection()
    }

    component ShelfLabel: Text {
        color: window.muted
        font.pixelSize: 14
        textFormat: Text.PlainText
    }

    component SectionLabel: ShelfLabel {
        color: window.muted
        font.pixelSize: 13
        font.weight: Font.DemiBold
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 64
            color: window.panel

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: window.compact ? 12 : 32
                anchors.rightMargin: anchors.leftMargin
                spacing: window.compact ? 6 : 12

                Controls.AbstractButton {
                    id: aboutButton
                    text: "ZimShelf"
                    Accessible.name: qsTr("About ZimShelf")
                    hoverEnabled: true
                    focusPolicy: Qt.StrongFocus
                    padding: 0
                    implicitWidth: contentItem.implicitWidth
                    implicitHeight: contentItem.implicitHeight + 8
                    onClicked: aboutDialog.open()

                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.delay: 600
                    Controls.ToolTip.text: Accessible.name

                    background: Rectangle {
                        radius: 8
                        color: aboutButton.hovered || aboutButton.down ? window.surface : "transparent"
                        border.width: aboutButton.visualFocus ? 1 : 0
                        border.color: window.accent
                    }

                    contentItem: RowLayout {
                        spacing: window.compact ? 6 : 12

                        Image {
                            Layout.preferredWidth: window.compact ? 28 : 36
                            Layout.preferredHeight: Layout.preferredWidth
                            source: "qrc:/assets/zimshelf-logo.png"
                            sourceSize.width: 72
                            sourceSize.height: 72
                            fillMode: Image.PreserveAspectFit
                        }

                        ShelfLabel {
                            text: aboutButton.text
                            color: window.ink
                            font.pixelSize: window.compact ? 16 : 19
                            font.weight: Font.DemiBold
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                ShelfButton {
                    text: window.showLibrary ? (window.hasArchive ? qsTr("Reader") : qsTr("Home")) : qsTr("Library")
                    onClicked: {
                        window.showLibrary = !window.showLibrary
                        if (!window.showLibrary) {
                            if (window.hasArchive)
                                reader.forceActiveFocus()
                            else
                                window.showSearch = false
                        }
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
                    primary: !window.hasArchive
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
            id: library
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: window.showLibrary
            catalog: window.catalog
            shelf: window.shelf
            onImportRequested: filePicker.open()
            onOpenRequested: (source, article, offset, highlight) => window.openArchive(source, article, offset, highlight)
            onSearchRequested: window.focusSearch(true)
        }

        Flickable {
            id: welcome

            visible: !window.hasArchive && !window.showLibrary && !window.showSearch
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
                        radius: 18
                        border.color: window.rule
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0; color: "#ffffff" }
                            GradientStop { position: 1; color: "#eeebfc" }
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

                                ShelfLabel {
                                    Layout.fillWidth: true
                                    text: qsTr("Read offline")
                                    color: window.ink
                                    font.pixelSize: window.compact ? 35 : 55
                                    font.weight: Font.DemiBold
                                    wrapMode: Text.Wrap
                                }

                                ShelfLabel {
                                    Layout.fillWidth: true
                                    text: qsTr("Open a ZIM file from your device or find an archive in the Kiwix catalogue.")
                                    font.pixelSize: 16
                                    lineHeight: 1.25
                                    wrapMode: Text.WordWrap
                                }

                                ColumnLayout {
                                    Layout.topMargin: 5
                                    spacing: 8

                                    ShelfButton {
                                        primary: true
                                        text: qsTr("Open a ZIM file")
                                        onClicked: filePicker.open()
                                    }

                                    ShelfButton {
                                        text: qsTr("Browse catalogue")
                                        onClicked: {
                                            library.page = 2
                                            window.showLibrary = true
                                        }
                                    }
                                }
                            }

                            ShelfArtwork {
                                visible: !window.compact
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
            visible: !window.showLibrary && (window.hasArchive || window.showSearch)
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                visible: !window.compact || window.showSearch || !window.hasArchive
                Layout.fillWidth: window.compact || !window.hasArchive
                Layout.fillHeight: true
                Layout.preferredWidth: 278
                color: window.surface

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 14

                    SectionLabel {
                        visible: window.hasArchive && !window.librarySearch
                        text: qsTr("Current archive")
                    }

                    ShelfLabel {
                        Layout.fillWidth: true
                        visible: window.hasArchive && !window.librarySearch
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
                        visible: window.hasArchive && !window.librarySearch
                        implicitHeight: 1
                        color: window.rule
                    }

                    SectionLabel { text: window.librarySearch ? qsTr("Search your library") : qsTr("Find an article") }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: window.hasArchive && window.shelf.archives.length > 0
                        spacing: 5

                        ShelfButton {
                            Layout.fillWidth: true
                            text: qsTr("Current")
                            Accessible.name: qsTr("Search the current archive")
                            Accessible.checkable: true
                            Accessible.checked: !window.librarySearch
                            primary: !window.librarySearch
                            onClicked: window.focusSearch(false)
                        }

                        ShelfButton {
                            Layout.fillWidth: true
                            text: qsTr("All archives")
                            Accessible.checkable: true
                            Accessible.checked: window.librarySearch
                            primary: window.librarySearch
                            onClicked: window.focusSearch(true)
                        }
                    }

                    Controls.TextField {
                        id: query
                        Layout.fillWidth: true
                        implicitHeight: 46
                        leftPadding: 12
                        rightPadding: 12
                        color: window.ink
                        placeholderTextColor: window.muted
                        selectionColor: window.accent
                        selectedTextColor: window.palette.highlightedText
                        placeholderText: window.librarySearch ? qsTr("Search all saved archives")
                            : window.archive.hasFullText ? qsTr("Search articles") : qsTr("Search titles")
                        Accessible.name: placeholderText
                        selectByMouse: true
                        maximumLength: 300
                        inputMethodHints: Qt.ImhNoAutoUppercase
                        background: Rectangle {
                            radius: 10
                            color: window.panel
                            border.width: query.activeFocus ? 2 : 1
                            border.color: query.activeFocus ? window.accent : window.rule
                        }
                        onAccepted: window.submitSearch()
                        onTextEdited: {
                            if (!text.trim() && window.submittedQuery.length > 0)
                                window.submitSearch()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        ShelfButton {
                            Layout.fillWidth: true
                            primary: true
                            text: qsTr("Search")
                            enabled: query.text.trim().length > 0
                            onClicked: window.submitSearch()
                        }
                        ShelfButton {
                            visible: window.librarySearch
                            text: window.filteredSearch ? qsTr("Filters (%1)").arg(Number(!!window.archiveFilter) + Number(!!window.languageFilter))
                                                        : qsTr("Filters")
                            onClicked: filterDialog.open()
                        }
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
                        reuseItems: true
                        spacing: 5
                        model: window.archive.results
                        activeFocusOnTab: count > 0
                        keyNavigationEnabled: true
                        Controls.ScrollBar.vertical: ShelfScrollBar { x: results.width - width }

                        onModelChanged: currentIndex = count > 0 ? 0 : -1
                        Keys.onReturnPressed: {
                            if (currentIndex >= 0)
                                window.openSearchResult(model[currentIndex])
                        }

                        delegate: ShelfButton {
                            required property var modelData
                            width: Math.max(0, results.width - 18)
                            text: window.librarySearch ? qsTr("%1 · %2").arg(modelData.title).arg(modelData.archiveTitle)
                                                       : modelData.title
                            labelAlignment: Text.AlignLeft
                            current: results.activeFocus && ListView.isCurrentItem
                            Controls.ToolTip.visible: hovered && labelTruncated
                            Controls.ToolTip.text: text
                            onClicked: window.openSearchResult(modelData)
                        }
                    }
                }
            }

            ColumnLayout {
                visible: window.hasArchive && (!window.compact || !window.showSearch)
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: toolbar.implicitHeight + 16
                    color: window.panel

                    GridLayout {
                        id: toolbar
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        anchors.topMargin: 8
                        anchors.bottomMargin: 8
                        columns: window.width < 540 ? 2 : window.width < 1024 ? 4 : 7
                        columnSpacing: 7
                        rowSpacing: 7

                        ShelfButton {
                            text: qsTr("Back")
                            enabled: !!window.reader && window.reader.canGoBack
                            onClicked: reader.goBack()
                        }
                        ShelfButton {
                            text: qsTr("Forward")
                            enabled: !!window.reader && window.reader.canGoForward
                            onClicked: reader.goForward()
                        }
                        ShelfButton {
                            text: qsTr("Contents")
                            onClicked: window.openArticle(window.archive.home)
                        }
                        ShelfButton {
                            text: window.pageBookmarked ? qsTr("Saved") : qsTr("Save page")
                            Accessible.name: window.pageBookmarked ? qsTr("Remove bookmark") : qsTr("Save bookmark")
                            primary: window.pageBookmarked
                            enabled: window.canSaveArticle
                            onClicked: window.toggleBookmark()
                        }
                        ShelfButton {
                            text: qsTr("Reader settings")
                            onClicked: readerSettings.open()
                        }
                        ShelfButton {
                            text: qsTr("Save options")
                            enabled: window.canSaveArticle
                            onClicked: saveMenu.open()
                            Controls.Menu {
                                id: saveMenu
                                Controls.MenuItem {
                                    text: qsTr("Highlight selection")
                                    onTriggered: window.highlightSelection()
                                }
                                Controls.MenuItem {
                                    text: qsTr("Add to collection")
                                    onTriggered: collectionPicker.open()
                                }
                            }
                        }
                        Item {
                            visible: toolbar.columns === 7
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

                Kirigami.InlineMessage {
                    Layout.fillWidth: true
                    visible: window.notice.length > 0
                    showCloseButton: true
                    onVisibleChanged: if (!visible) window.notice = ""
                    text: window.notice
                }

                Loader {
                    id: readerLoader
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    active: false
                    sourceComponent: WebEngineView {
                        backgroundColor: window.shelf.darkReader ? "#171b27" : "#fffefc"
                        url: "about:blank"
                        settings.javascriptEnabled: false
                        settings.localContentCanAccessRemoteUrls: false
                        settings.localContentCanAccessFileUrls: false
                        settings.javascriptCanOpenWindows: false
                        settings.errorPageEnabled: false
                        settings.focusOnNavigationEnabled: false
                        onUrlChanged: window.trackReadingPosition()
                        onContentsSizeChanged: if (window.restoringPosition) readingRestore.restart()
                        onWidthChanged: if (window.restoringPosition) readingRestore.restart()
                        onHeightChanged: if (window.restoringPosition) readingRestore.restart()

                        onNavigationRequested: function (request) {
                            if (window.archive.owns(request.url) || request.url.toString() === "about:blank")
                                return
                            request.action = WebEngineNavigationRequest.IgnoreRequest
                            if (request.isMainFrame)
                                window.notice = qsTr("This link points outside the open archive.")
                        }

                        onLoadingChanged: function (load) {
                            if (!window.archive.owns(load.url))
                                return
                            if (load.status === WebEngineView.LoadStartedStatus) {
                                window.saveReadingPosition()
                                readingRestore.stop()
                                window.readingArticle = ""
                                window.restoringPosition = false
                                window.articleError = ""
                                window.notice = ""
                            }
                            if (window.resetReaderHistory
                                    && (load.status === WebEngineView.LoadSucceededStatus
                                        || load.status === WebEngineView.LoadFailedStatus)) {
                                history.clear()
                                window.resetReaderHistory = false
                            }
                            if (load.status === WebEngineView.LoadSucceededStatus) {
                                window.applyReaderPreferences()
                                window.startReading(load.url)
                                window.applyHighlights()
                            }
                            if (load.status === WebEngineView.LoadFailedStatus && load.url.toString() === window.resumeUrl) {
                                window.resumeUrl = ""
                                window.openArticle(window.archive.home)
                                return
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
}
