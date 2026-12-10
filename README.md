<p align="center">
  <img src="assets/zimshelf-logo.png" width="96" height="96" alt="ZimShelf logo: three books stacked into the letter Z on a shelf">
</p>

<h1 align="center">ZimShelf</h1>

<p align="center"><em>Read, search and organize ZIM archives offline on Linux.</em></p>

<p align="center">
  <a href="https://github.com/ahmershahdev/zimshelf/releases/latest"><img src="https://img.shields.io/github/v/release/ahmershahdev/zimshelf?color=2f7d5b" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPL--3.0--or--later-3daee9" alt="GPL-3.0-or-later licence"></a>
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599c?logo=cplusplus&logoColor=white" alt="C++17">
  <img src="https://img.shields.io/badge/Qt-6.8-41cd52?logo=qt&logoColor=white" alt="Qt 6.8">
  <img src="https://img.shields.io/badge/KDE%20Kirigami-6-1d99f3?logo=kde&logoColor=white" alt="KDE Frameworks 6 Kirigami">
  <img src="https://img.shields.io/badge/Debian-13-a81d33?logo=debian&logoColor=white" alt="Debian 13 package">
</p>

<p align="center">
  <a href="https://ahmershah.dev/projects/zimshelf">Project page</a> ·
  <a href="https://ahmershah.dev/projects/zimshelf/walkthrough-720.mp4">Walkthrough video (1:38)</a> ·
  <a href="https://ahmershah.dev/blogs/zimshelf-case-study-offline-zim-reader-for-linux">Case study</a> ·
  <a href="https://ahmershah.dev/blogs/half-a-file-is-only-useful-if-its-the-same-file">Article: Half a file is only useful if it's the same file</a>
</p>

ZimShelf is a Linux desktop reader for [ZIM archives](https://wiki.openzim.org/wiki/ZIM_file_format), the offline
format Kiwix uses for Wikipedia, Wiktionary, Project Gutenberg and other reference collections. It remembers where
you stopped reading, searches one archive or your whole library, and keeps bookmarks, highlights and reading
collections on your device. It can also browse the Kiwix catalogue and download archives, pausing and resuming large
transfers without starting over.

![ZimShelf displaying the Field atlas example, with archive search and reader controls](docs/images/reader.png)

The reader above shows the repository's [Field atlas example](examples/field-atlas). The
[screenshot gallery](docs/wiki/Screenshots.md) also shows the library, Storage and About views.

## Contents

- [Get started](#get-started)
- [What you can do](#what-you-can-do)
- [Install](#install)
- [Build from source](#build-from-source)
- [Architecture](#architecture)
- [Testing](#testing)
- [Documentation](#documentation)
- [Maintainer and support](#maintainer-and-support)

## Get started

1. Download the Debian 13 package from [GitHub Releases](https://github.com/ahmershahdev/zimshelf/releases), or
   [build from source](#build-from-source) or [build the Flatpak](#flatpak).
2. Open ZimShelf and choose **Open archive** to select a local `.zim` file. To get one from Kiwix, open
   **Library → Catalogue**.
3. Search the current archive or switch to **All archives**. Use **Save page** for a bookmark, or **Save options** for
   highlights and collections.

## What you can do

| Task | Where to find it |
| --- | --- |
| Reopen the last article at the same reading position | **Library → Archives** |
| Change text size, line spacing and dark pages | **Reader settings** |
| Search one archive, or every archive by title and language | **Current** / **All archives → Filters** |
| Keep articles, passages and reading lists | **Library → Bookmarks**, **Highlights** or **Collections** |
| Browse the Kiwix catalogue and download an archive | **Library → Catalogue** |
| Check archive health, disk use and unfinished downloads | **Library → Storage** |

| Shortcut | Action |
| --- | --- |
| **Ctrl+O** | Open an archive |
| **Ctrl+F** | Focus search |
| **Ctrl+D** | Save the current page |
| **Ctrl+Shift+H** | Highlight the selected text |
| **F1** | About ZimShelf, with the installed version |

<details>
<summary>How reading, search and downloads behave</summary>

- **Offline by design.** Articles load from the archive through a private `zimshelf:` URL scheme. Requests from an
  article to the network are blocked, so a page cannot load remote scripts, images or trackers.
- **Search.** ZimShelf uses an archive's full-text index when it has one and falls back to title suggestions when it
  does not. Library search returns up to 12 results per archive and 180 in total. Language filters use the archive's
  own metadata.
- **Saved reading.** Bookmarks keep the scroll position. Highlights store the quoted text with a little context on
  each side, so they still find their place after the window is resized or the type size changes. Collections can mix
  articles from several archives and hold a note for each article.
- **Library entries.** Removing an archive from the library removes its shortcut and leaves the ZIM file and your
  saved items on disk. If you move a ZIM file, open it again from its new location.
- **Downloads.** Catalogue results show the download size when Kiwix provides it. **Pause** stops a transfer, and
  **Unfinished downloads** resumes it, including after a restart, when the server supports byte ranges and confirms
  the file has not changed. Otherwise the download starts again from zero. Discarding a partial download asks for
  confirmation.
- **Storage.** Downloads are saved in the `archives` folder under ZimShelf's application data directory; the
  **Archives** tab shows each file's location. Browsing the catalogue and downloading need an internet connection.
  Reading never does.

</details>

## Install

### Debian package

For Debian 13 on the architecture named in the file, download the `.deb` from
[Releases](https://github.com/ahmershahdev/zimshelf/releases) and install it with apt. Each release lists the
package's SHA-256 checksum in `SHA256SUMS`.

```sh
sha256sum -c SHA256SUMS --ignore-missing
sudo apt install ./zimshelf_<version>_<arch>.deb
```

### Flatpak

Install `flatpak` and `flatpak-builder`, then build from this checkout with the Flathub runtime and SDK.

```sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak-builder --user --install --install-deps-from=flathub --force-clean \
  ../zimshelf-flatpak-build packaging/io.github.ahmershahdev.zimshelf.yml
flatpak run io.github.ahmershahdev.zimshelf
```

**Open archive** uses the desktop file picker. To pass a file from the terminal, forward it through the Flatpak
document portal.

```sh
flatpak run --file-forwarding io.github.ahmershahdev.zimshelf @@ /path/to/archive.zim @@
```

## Build from source

You need a C++17 compiler, CMake 3.21 or later, pkg-config, Qt 6.8 or later (Quick, Quick Controls, Quick Dialogs,
Concurrent, Network and WebEngine Quick), KDE Frameworks 6 Kirigami, and libzim 9 or later with Xapian search
support. Install both the development packages and the matching QML modules. On Debian 13:

```sh
sudo apt install build-essential ca-certificates cmake pkg-config libxkbcommon-dev \
  qt6-declarative-dev qt6-webengine-dev libkirigami-dev libzim-dev \
  qml6-module-org-kde-kirigami qml6-module-qtwebengine \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-dialogs \
  qml6-module-qtquick-layouts qml6-module-qtquick-window qml6-module-qtqml-workerscript
```

Build and run from the repository root. Pass a path to open an archive at launch.

```sh
cmake -S . -B build
cmake --build build
./build/zimshelf /path/to/archive.zim
```

To add ZimShelf to the application menu and to **Open With** for `.zim` files, install it under `/usr/local`. The
database commands come from `shared-mime-info` and `desktop-file-utils`.

```sh
sudo cmake --install build --prefix /usr/local
sudo update-mime-database /usr/local/share/mime
sudo update-desktop-database /usr/local/share/applications
```

To build the Debian package yourself, install `dpkg-dev` and `file`, then run `cpack --config build/CPackConfig.cmake`.

## Architecture

ZimShelf is written in **C++17** with **Qt 6.8**, **QML/Qt Quick** and **KF6 Kirigami**. **Qt WebEngine** renders
article HTML, **libzim** reads and searches archives, **QSettings** stores the library and reader preferences, and
**Qt Network** talks to the Kiwix catalogue over HTTPS.

```mermaid
flowchart LR
    UI[Qt Quick and Kirigami] --> Reader[Qt WebEngine]
    Reader -->|zimshelf: scheme| Archive[ArchiveReader and libzim]
    Archive --> ZIM[(Local ZIM files)]
    UI --> Shelf[ShelfStore]
    Shelf --> Local[(QSettings)]
    UI --> Catalog[Catalogue and downloads]
    Catalog <-->|HTTPS and OPDS| Kiwix[Kiwix]
    Catalog --> ZIM
```

| Path | What it holds |
| --- | --- |
| `src/archive.*` | Opening archives, the `zimshelf:` URL scheme handler and search |
| `src/catalog.*` | The Kiwix OPDS catalogue, downloads, pause and resume |
| `src/shelfstore.*` | Library, bookmarks, highlights, collections and reader preferences |
| `qml/` | The Kirigami interface: reader, library, catalogue, collections and storage |
| `assets/reader.*` | Article styling and the highlight anchoring script |
| `packaging/` | Desktop entry, AppStream metadata, MIME type and Flatpak manifest |
| `tests/` | The Docker integration journeys and the coverage report |

The [architecture page](docs/wiki/Architecture.md) has the [data model](docs/wiki/Architecture.md#data-model), the
[article request flow](docs/wiki/Architecture.md#opening-an-article) and the
[download lifecycle](docs/wiki/Architecture.md#download-lifecycle).

## Testing

Five user journeys run in separate Debian 13 containers with no network access. The reader journey drives the real
Qt window under Xvfb, and the downloader journey talks to a local HTTPS fixture that supports byte ranges.

```sh
docker compose build reader
docker compose up --no-build
```

The coverage service runs after all five journeys pass. See [Testing](docs/wiki/Testing.md) for what each journey
checks and the latest results.

## Documentation

- [User guide](docs/wiki/User-Guide.md) and the [GitHub Wiki](https://github.com/ahmershahdev/zimshelf/wiki)
- [Architecture and data model](docs/wiki/Architecture.md)
- [Testing and coverage](docs/wiki/Testing.md)
- [Releases and packaging](docs/wiki/Releasing.md)
- [Changelog](CHANGELOG.md)
- [Contributing](CONTRIBUTING.md), [code of conduct](CODE_OF_CONDUCT.md) and [security policy](SECURITY.md)
- [Project index for language models](llms.txt) and the [expanded reference](llms-full.txt)

### Elsewhere

- [Project page](https://ahmershah.dev/projects/zimshelf) with screenshots and the narrated walkthrough
- [Case study](https://ahmershah.dev/blogs/zimshelf-case-study-offline-zim-reader-for-linux): the design, the
  offline guarantees, the test journeys and what I'd change
- [Half a file is only useful if it's the same file](https://ahmershah.dev/blogs/half-a-file-is-only-useful-if-its-the-same-file):
  how ZimShelf decides whether a paused download can resume
- [Project site](https://zimshelf.ahmershah.dev/)

## Licence

ZimShelf is licensed under [GPL-3.0-or-later](LICENSE). It is independent of [Kiwix](https://kiwix.org). Content
inside a ZIM archive is covered by that archive's own licence.

## Maintainer and support

Syed Ahmer Shah ([ahmershah.dev](https://ahmershah.dev/)) maintains ZimShelf. It was built with Codex and Claude Code
as coding agents. Choose the logo in the app or press **F1** for the installed version and contact details.

- General support: [support@ahmershah.dev](mailto:support@ahmershah.dev)
- Bugs and feature requests: [GitHub Issues](https://github.com/ahmershahdev/zimshelf/issues)
- Vulnerabilities: report privately as described in the [security policy](SECURITY.md)
