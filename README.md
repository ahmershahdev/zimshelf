<img src="assets/zimshelf-logo.png" width="64" height="64" alt="">

# ZimShelf

**An offline ZIM reader for Linux.** Search across saved archives, resume where you left off, and keep bookmarks, highlights, and reading collections on your device.

[Download](https://github.com/ahmershahdev/zimshelf/releases) · [Project site](https://ahmershahdev.github.io/zimshelf/) · [Project details](http://ahmershah.dev/projects/zimshelf) · [GitHub Wiki](https://github.com/ahmershahdev/zimshelf/wiki)

![ZimShelf displaying the Field atlas, with archive search and reader controls](docs/images/reader.png)

[View screenshots of the library and storage panel](docs/wiki/Screenshots.md).

## Get started

1. Download the Debian 13 package for your architecture from [GitHub Releases](https://github.com/ahmershahdev/zimshelf/releases). You can also [build from source](#build-from-source) or [build the Flatpak](#build-and-install-the-flatpak).
2. Open ZimShelf and choose **Open archive** to select a local `.zim` file. To get another archive from Kiwix, open **Library → Catalogue**.
3. Search the current archive or switch to **All archives**. Use **Save page** for a bookmark or **Save options** for highlights and collections.

## Reading and library tools

| Task | Where to find it |
| --- | --- |
| Reopen the last article and reading position | **Library → Archives** |
| Adjust type size, spacing, and dark pages | **Reader settings** |
| Search by archive or language | **All archives → Filters** |
| Organize saved passages and articles | **Library → Bookmarks**, **Highlights**, or **Collections** |
| Check archive health and manage partial downloads | **Library → Storage** |

<details>
<summary>Reader behavior, shortcuts, and local storage</summary>

ZimShelf uses Qt and Kirigami. It opens maximized and adapts to narrow Plasma windows, where **Search** and **Reader** switch between panels. **Ctrl+O** opens an archive, **Ctrl+F** focuses search, and **Contents** opens the archive’s start page. The screenshots use the [Field atlas example](examples/field-atlas).

Search uses an archive’s full-text index when available and falls back to titles. Library search returns up to 12 results per archive and 180 total. Language filters use archive metadata. Collections support notes, ordering, and articles from multiple archives.

Removing an archive from the library removes its shortcut and leaves its ZIM file and bookmarks on disk. If you move a ZIM, open it again from its new location.

Catalogue results show download sizes when available. Finished archives appear in **Archives**. Use **Pause** to stop a transfer, then resume it from **Unfinished downloads**, including after a restart, when the server supports byte ranges and confirms the file is unchanged. Discarding a partial download requires confirmation.

Downloads are stored in the `archives` folder under ZimShelf's application data directory. The **Archives** tab shows each file's location. Catalogue searches and downloads require an internet connection. You can read the downloaded ZIM offline.

</details>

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

- [User guide](docs/wiki/User-Guide.md)
- [Architecture and data model](docs/wiki/Architecture.md)
- [Contributing](CONTRIBUTING.md)
- [Code of conduct](CODE_OF_CONDUCT.md)
- [Security policy](SECURITY.md)
- [Docker integration journeys and coverage](docs/wiki/Testing.md)
- [Release and packaging notes](docs/wiki/Releasing.md)
- [Project index for language models](llms.txt)
- [Expanded project reference](llms-full.txt)
- [GNU GPL v3 license text](LICENSE)

ZimShelf is licensed under GPL-3.0-or-later and is independent of [Kiwix](https://kiwix.org). Content inside a ZIM archive is governed by its own licensing terms.
