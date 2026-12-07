# Architecture and data model

## Application flow

```mermaid
flowchart LR
    QML[Qt Quick and Kirigami interface]
    Reader[Qt WebEngine reader]
    Archive[ArchiveReader and libzim]
    Shelf[ShelfStore]
    Settings[(Local QSettings)]
    Catalog[Catalogue and download client]
    OPDS[Kiwix HTTPS catalogue]
    Files[(Local ZIM and partial files)]

    QML --> Reader
    QML --> Archive
    QML --> Shelf
    QML --> Catalog
    Reader -->|Archive URL scheme| Archive
    Archive --> Files
    Shelf --> Settings
    Catalog --> Settings
    Catalog <-->|HTTPS| OPDS
    Catalog --> Files
```

Archive opens resolve a local file path and create a reader-specific origin. Search and archive inspection run on worker threads. The reader and the catalogue use separate network paths. A download can add a verified file to the library after it finishes.

## Data relationships

This diagram describes logical records. ZimShelf stores these records in QSettings and reads article content from ZIM files.

```mermaid
erDiagram
    ARCHIVE ||--o{ ARTICLE : contains
    ARCHIVE ||--o| READING_POSITION : remembers
    ARTICLE ||--o{ BOOKMARK : has
    ARTICLE ||--o{ HIGHLIGHT : has
    ARTICLE ||--o{ COLLECTION_ITEM : references
    COLLECTION ||--o{ COLLECTION_ITEM : orders
    DOWNLOAD |o--o| ARCHIVE : produces

    ARCHIVE {
        string source_url PK
        string title
    }
    ARTICLE {
        string archive_reference
        string source_url FK
    }
    READING_POSITION {
        string source_url FK
        string article_reference
        float scroll_fraction
    }
    BOOKMARK {
        string source_url FK
        string article_reference
        float scroll_fraction
    }
    HIGHLIGHT {
        string id PK
        string source_url FK
        string quote
        int text_offset
    }
    COLLECTION {
        string id PK
        string name
    }
    COLLECTION_ITEM {
        string collection_id FK
        string article_reference
        int order
        string note
    }
    DOWNLOAD {
        string remote_url PK
        string validator
        int received_bytes
    }
```
