# Architecture and data model

## Technology stack

| Layer | Technology | Responsibility |
| --- | --- | --- |
| Desktop UI | QML, Qt Quick, Qt Quick Controls, KF6 Kirigami | Reader, search, library, settings, and file dialogs |
| Article rendering | Qt WebEngine Quick | Render local HTML, navigate articles, and paint highlights |
| Archive access | C++17, libzim 9+, Xapian-backed indexes | Read entries and metadata, search full text, and fall back to titles |
| Background work | Qt Concurrent | Search multiple archives and inspect library files |
| Local persistence | QSettings and the Linux filesystem | Store reading records, preferences, and download state |
| Catalogue | Qt Network, HTTPS, and Kiwix OPDS | Browse ZIM files and resume compatible transfers |
| Build and QA | CMake 3.21+, CPack, Flatpak, CTest, Docker Compose | Build and package the app, verify journeys, and measure GCC coverage |

Qt 6.8 or later is required. See the [build instructions](https://github.com/ahmershahdev/zimshelf#build-from-source) for development packages and runtime QML modules.

## Application flow

```mermaid
flowchart LR
    UI[Qt Quick and Kirigami] --> Web[Qt WebEngine]
    Web -->|Local archive scheme| Archive[ArchiveReader and libzim]
    Archive --> ZIM[(Local ZIM files)]
    UI --> Shelf[ShelfStore]
    Shelf --> Settings[(QSettings)]
    UI --> Catalog[Catalogue and downloads]
    Catalog <-->|HTTPS and OPDS| Kiwix[Kiwix]
    Catalog --> ZIM
    Catalog --> Settings
```

Archive opens resolve a local file path and create a reader origin. Search and archive inspection run on worker threads. The article renderer uses the custom `zimshelf` scheme. Qt Network handles remote catalogue requests and downloads.

## Opening an article

```mermaid
sequenceDiagram
    actor User
    participant UI as Qt Quick reader
    participant Archive as ArchiveReader
    participant ZIM as libzim
    participant Web as Qt WebEngine
    participant Shelf as ShelfStore
    User->>UI: Open a saved archive
    UI->>Archive: Open local ZIM
    Archive->>ZIM: Read title and entry page
    UI->>Shelf: Retrieve the reading checkpoint
    UI->>Web: Load the article URL
    Web->>Archive: Request bytes via the zimshelf scheme
    Archive->>ZIM: Resolve and read the entry
    Archive-->>Web: Return HTML and local resources
    UI->>Shelf: Save the reading position
```

The reader blocks external navigation and disables archive scripts. Reader-owned JavaScript runs in an isolated WebEngine world to apply preferences, read selection anchors, and display highlights.

## Data model

The ERD shows logical records. `ARCHIVE` and `ARTICLE` are local files and their entries. QSettings stores the other records and preferences. An article reference is scoped to its source archive. Removing a library shortcut preserves the file and saved reading records.

```mermaid
erDiagram
    ARCHIVE ||--o| LIBRARY_ENTRY : registered_as
    ARCHIVE ||--o{ ARTICLE : contains
    ARCHIVE ||--o| READING_POSITION : remembers
    ARTICLE ||--o{ READING_POSITION : resumes_at
    ARTICLE ||--o{ BOOKMARK : has
    ARTICLE ||--o{ HIGHLIGHT : has
    ARTICLE ||--o{ COLLECTION_ITEM : referenced_by
    COLLECTION ||--o{ COLLECTION_ITEM : orders
    DOWNLOAD |o--o| ARCHIVE : produces

    ARCHIVE {
        string source_url PK
    }
    LIBRARY_ENTRY {
        string source_url PK, FK
        string title
    }
    ARTICLE {
        string source_url PK, FK
        string article_reference PK
    }
    READING_POSITION {
        string source_url PK, FK
        string article_reference FK
        float scroll_fraction
    }
    BOOKMARK {
        string source_url PK, FK
        string article_reference PK, FK
        float scroll_fraction
    }
    HIGHLIGHT {
        string id PK
        string source_url FK
        string article_reference FK
        string quote
        int text_offset
    }
    COLLECTION {
        string id PK
        string name
    }
    COLLECTION_ITEM {
        string collection_id PK, FK
        string source_url PK, FK
        string article_reference PK, FK
        int position_in_list
        string note
    }
    DOWNLOAD {
        string remote_url PK
        string validator
        int partial_file_size
    }
```

Collection order follows the stored item list. Download progress uses the partial file's byte count. Resumable transfers retain a strong ETag or a qualifying Last-Modified value.

## Download lifecycle

```mermaid
stateDiagram-v2
    [*] --> Downloading: Select Download
    Downloading --> Paused: Keep usable partial and validator
    Paused --> Downloading: Resume with Range and If-Range
    Paused --> Discarded: Confirm discard
    Downloading --> Saved: Validate ZIM and save file
    Downloading --> Stopped: Failure or unusable partial
    Stopped --> Downloading: Start again from catalogue
    Saved --> [*]: Register archive in the library
    Discarded --> [*]
```

A full response to a resume request starts the file from the beginning. Before registering a finished archive in the library, ZimShelf checks its size when known and confirms that libzim can open it.

Opening an archive does not verify its internal checksum. If a server ignores `If-Range`, omits the ETag on its partial response and offers a different file of exactly the same size, the pieces can be joined without an error. Run `zimcheck -C archive.zim` to verify a resumed download. [Half a file is only useful if it's the same file](https://ahmershah.dev/blogs/half-a-file-is-only-useful-if-its-the-same-file) describes the six cases that were tested.

## Source map

| Component | Implementation |
| --- | --- |
| Bootstrap and reader request policy | [`src/main.cpp`](https://github.com/ahmershahdev/zimshelf/blob/main/src/main.cpp) |
| Archive access and search | [`src/archive.cpp`](https://github.com/ahmershahdev/zimshelf/blob/main/src/archive.cpp) |
| Library state and archive inspection | [`src/shelfstore.cpp`](https://github.com/ahmershahdev/zimshelf/blob/main/src/shelfstore.cpp) |
| Catalogue and downloads | [`src/catalog.cpp`](https://github.com/ahmershahdev/zimshelf/blob/main/src/catalog.cpp) |
| Desktop views and article styles | [`qml/`](https://github.com/ahmershahdev/zimshelf/tree/main/qml) and [`assets/`](https://github.com/ahmershahdev/zimshelf/tree/main/assets) |
