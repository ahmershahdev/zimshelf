# Testing and coverage

The Docker Compose suite runs five isolated user journeys. The reader uses the actual Qt window under Xvfb. Each journey creates fresh settings and its own copies of the test archives.

| Journey | Checks |
| --- | --- |
| Reader | Archive links, blocked external navigation, search, preferences, bookmarks, selection highlights and restart restoration |
| Curator | Collections, article order, notes, duplicate prevention, bookmarks and highlights |
| Librarian | Cross-archive search, language metadata, missing and invalid files, storage information |
| Downloader | HTTPS catalogue, pagination, retry, duplicate request coalescing, progress, pause, discard, resume and downloaded bytes |
| Returning reader | Missing and invalid archive recovery, superseded searches, shortcut removal, retained bookmarks and reopening |

## Run in Docker

```sh
docker compose build reader
docker compose up --no-build
```

The coverage service starts after all five journeys succeed. The shared volume holds coverage counters, so each journey uses the executable from the rebuilt image. Set `ZIMSHELF_QA_BUILD_VOLUME` to a new Docker volume name for fresh counters. The downloader journey uses a local HTTPS fixture with byte-range support. The Compose test containers have no external network access.

## Run on Linux

```sh
cmake -S . -B build -DZIMSHELF_BUILD_TESTS=ON -DZIMSHELF_COVERAGE=ON
cmake --build build
ctest --test-dir build --output-on-failure
python3 tests/coverage_report.py . build
```

GCC measures C++ line and branch coverage. The QML interface, HTML, and platform behavior use separate verification paths.

## Verification after the reader and QA update

All five journeys passed across the Debian 13 release build runs. The Qt reader passed on a targeted rerun, and the download fixture verified pause, discard, and byte-for-byte resumption. Docker Desktop interrupted the combined container run, and the instrumented reader hit a WebEngine startup timeout on its separate rerun.

## Historical ZimShelf 0.2.0 coverage

All four journeys passed in separate network-isolated Debian 13 containers. The catalogue journey verified byte-for-byte download resumption against the local HTTPS fixture.

| C++ coverage | Covered | Percentage |
| --- | ---: | ---: |
| Lines | 835 of 1,005 | 83.1% |
| Branches | 1,241 of 2,890 | 42.9% |
