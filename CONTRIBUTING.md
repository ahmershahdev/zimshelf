# Contributing to ZimShelf

Read the [code of conduct](CODE_OF_CONDUCT.md) before participating. Use the [security policy](SECURITY.md) for vulnerabilities.

## Issues and pull requests

Use [GitHub Issues](https://github.com/ahmershahdev/zimshelf/issues) for bugs and feature requests. For a bug, include the OS, Qt version, ZimShelf version or commit, reproduction steps, and the expected and actual behavior. If an archive is relevant, give its name and edition or share a small redistributable example. Remove personal paths or other sensitive information from logs and screenshots.

For changes to the reader format, storage, or user-facing workflow, describe the approach in an issue so the maintainer can review it with you. Keep pull requests focused and describe the behavior that changed and how you verified it. Include wide and narrow screenshots for visual changes.

## Development

Follow the [build instructions](README.md#build-from-source). C++ implements archive loading and search in `src/`. QML implements the responsive interface in `qml/`. The stylesheet for archive HTML is in `assets/reader.css`.

Run the [Docker integration journeys](docs/wiki/Testing.md) before shipping changes to storage, search, catalogue or reader behavior. The local noVNC preview can use [the branding script](scripts/brand-preview.py) with its web root and `assets/zimshelf-logo.png`.

For reader changes, open a redistributable ZIM, follow a relative article link, use Back and Forward, and search for a known title. Try an index-free archive when changing search. For library changes, save an article, restart ZimShelf, and reopen it from Bookmarks. Check that removing an archive shortcut leaves its ZIM file readable. Try a narrow window, tab navigation, and text selection when changing the interface. Report any cases you could not verify in the pull request.

Use the existing formatting and GPL-3.0-or-later SPDX identifiers in new source files. Submit only material you can contribute under the [project license](LICENSE).
