# Security policy

Project documentation and release links are available on the [official ZimShelf website](https://zimshelf.ahmershah.dev/).

## Supported version

ZimShelf is in early development. Security fixes target `main` and are delivered through release updates. Use a maintained Linux distribution and keep its Qt WebEngine packages current.

## Security and privacy boundaries

- The embedded reader disables archive JavaScript and access to local files or remote web content. Its request interceptor restricts the reader to the archive scheme, embedded data and a blank page. The application uses its own isolated script context for reading preferences, highlights and scroll restoration.
- The catalogue is the app's network client. It uses HTTPS, bounded feed responses and request timeouts. The client coalesces duplicate catalogue requests while one is in flight, and a file lock protects each resumable download.
- Library data, highlights, bookmarks and notes are kept locally. ZimShelf does not run a public API, accept form submissions, or require an account. GitHub handles collaboration and its own abuse controls.
- Keep the browser-based desktop preview bound to loopback. Treat it as local desktop access and keep it out of public search indexes.

## Report a vulnerability

Use [GitHub's private vulnerability form](https://github.com/ahmershahdev/zimshelf/security/advisories/new) if it is available. If the form is unavailable, email the maintainer privately at [support@ahmershah.dev](mailto:support@ahmershah.dev).

Include the affected commit or version, your OS and Qt version, what behavior you observed, the potential impact, and the steps the maintainer needs to verify it. Provide minimal files through the private channel if needed. Keep personal data and proprietary archive content out of reports.

Please coordinate public disclosure with the maintainer so there is time to verify the issue and prepare a fix. Use [GitHub Issues](https://github.com/ahmershahdev/zimshelf/issues) for ordinary bugs.
