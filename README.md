# ZimShelf

<img src="assets/zimshelf-logo.png" width="88" alt="ZimShelf">

ZimShelf is a native Linux desktop app for reading and organizing ZIM archives, including offline Wikipedia collections from [Kiwix](https://kiwix.org). It uses Qt and Kirigami, opens maximized, and adapts to narrow Plasma windows. The project is independent of Kiwix.

[Releases](https://github.com/ahmershahdev/zimshelf/releases) · [User guide](docs/wiki/User-Guide.md) · [Architecture and data model](docs/wiki/Architecture.md) · [Testing](docs/wiki/Testing.md)

## Screenshots

![ZimShelf reading the Field atlas with archive search and reader controls](docs/images/reader.png)

[View the library and storage screenshots](docs/wiki/Screenshots.md).

## Read an archive

The live demonstration uses the [Field atlas example](examples/field-atlas), a small collection of offline articles you can navigate and search.

Choose **Open archive** and select a local `.zim` file. ZimShelf opens the archive's start page and keeps article links and assets inside the archive. Search looks through article content when the archive has a full-text index and falls back to titles when it does not. **Ctrl+O** opens an archive and **Ctrl+F** focuses search.

The interface adapts to narrow windows. Use **Search** and **Reader** to switch between views on a narrow screen. **Reader settings** saves your choices for text size, line spacing, and dark pages across launches.

## Library and saved reading

Opening a readable ZIM adds it to **Library → Archives**. The library remembers the original file location across launches. In the reader, choose **Save page** to bookmark the current article or section. Open saved pages from **Library → Bookmarks**, even when their archive is closed.

Reopen an archive from the library to continue from its last article and scroll position. **Contents** opens its start page.

Choose **Search library** to find an article across saved archives. The reader's **Current** and **All archives** controls switch search scope. Library search returns up to 12 matches per archive, with a maximum of 180 results.

In **All archives → Filters**, narrow a search by archive or by the languages declared in archive metadata. Use **Save options** to highlight selected text or add an article to a collection. Collections support notes, ordering and articles from multiple archives. Find saved items under **Library → Bookmarks**, **Highlights**, or **Collections**.

Removing an archive from the library removes its shortcut and leaves its ZIM file and bookmarks on disk. If you move a ZIM, open it again from its new location.

## Download an archive

Open **Library → Catalogue** to browse or search the Kiwix catalogue. Each result shows its download size when Kiwix provides one. Select **Download**, then open the finished archive from the download status or the **Archives** tab. Choose **Pause** to stop a transfer. **Unfinished downloads** lets you resume later, even after restarting ZimShelf, when the server supports downloads by byte range and supplies a reliable file validator.

Downloads are stored in the `archives` folder under ZimShelf's application data directory. The **Archives** tab shows each file's location. Catalogue searches and downloads require an internet connection. You can read the downloaded ZIM offline.

Open **Library → Storage** to check for missing, unreadable or invalid files, see archive sizes and download-drive space, and resume or discard a partial download. Discard requires confirmation.

## Build from source

Use a Linux development environment with a C++17 compiler, CMake 3.21 or later, pkg-config, Qt 6.8 or later (Quick, Quick Controls, Quick Dialogs, Concurrent, Network, and WebEngine Quick), KDE Frameworks 6 Kirigami, and libzim 9 or later with Xapian search support. Install both the development packages and the corresponding QML modules.

On Debian 13, install the build and runtime dependencies with apt.

```sh
sudo apt install build-essential ca-certificates cmake pkg-config libxkbcommon-dev \
  qt6-declarative-dev qt6-webengine-dev libkirigami-dev libzim-dev \
  qml6-module-org-kde-kirigami qml6-module-qtwebengine \
  qml6-module-qtquick-controls qml6-module-qtquick-dialogs \
  qml6-module-qtquick-layouts qml6-module-qtquick-window qml6-module-qtqml-workerscript
```

Run these commands from the repository root.

```sh
cmake -S . -B build
cmake --build build
./build/zimshelf
```

Pass a file path to open it at launch.

```sh
./build/zimshelf /path/to/archive.zim
```

## Install on Linux

For Debian 13 on the architecture listed on an asset, download the `.deb` from [Releases](https://github.com/ahmershahdev/zimshelf/releases) and install it with `sudo apt install ./zimshelf_<version>_<arch>.deb`. To build the package, install `dpkg-dev` and `file`, then run `cpack --config build/CPackConfig.cmake`.

Install ZimShelf under `/usr/local` to add it to the application menu and make it available in the **Open With** menu for `.zim` files. Run these commands after building.

```sh
sudo cmake --install build --prefix /usr/local
sudo update-mime-database /usr/local/share/mime
sudo update-desktop-database /usr/local/share/applications
```

On Debian, the database commands are provided by `shared-mime-info` and `desktop-file-utils`.

## Build and install the Flatpak

On Linux, install `flatpak` and `flatpak-builder`, then build from this checkout with the Flathub runtime and SDK.

```sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak-builder --user --install --install-deps-from=flathub --force-clean \
  ../zimshelf-flatpak-build packaging/io.github.ahmershahdev.zimshelf.yml
flatpak run io.github.ahmershahdev.zimshelf
```

Use **Open archive** to choose a local file through the desktop file picker. To pass a file from the terminal, forward it through the Flatpak document portal.

```sh
flatpak run --file-forwarding io.github.ahmershahdev.zimshelf @@ /path/to/archive.zim @@
```

## Project information

- [Contributing](CONTRIBUTING.md)
- [Code of conduct](CODE_OF_CONDUCT.md)
- [Security policy](SECURITY.md)
- [Docker integration journeys and coverage](docs/wiki/Testing.md)
- [Release and packaging notes](docs/wiki/Releasing.md)
- [Project index for language models](llms.txt)
- [Expanded project reference](llms-full.txt)
- [GNU GPL v3 license text](LICENSE)

ZimShelf is licensed under GPL-3.0-or-later. Content inside a ZIM archive is governed by its own licensing terms.
