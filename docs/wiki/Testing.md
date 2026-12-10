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

## Latest results

The full suite ran on 10 December 2026 against the `main` branch, after the 0.2.0 release. All five journeys passed, each in its own network-isolated Debian 13 container.

| Journey | Result | Time |
| --- | --- | ---: |
| Reader | Passed | 181.6 s |
| Curator | Passed | 6.9 s |
| Librarian | Passed | 9.3 s |
| Downloader | Passed | 11.7 s |
| Returning reader | Passed | 8.3 s |

The reader journey takes longest because it starts the real Qt WebEngine window under Xvfb with software rendering.

| Source file | Lines | Branches |
| --- | ---: | ---: |
| `src/main.cpp` | 48 of 49 (98.0%) | 54 of 132 (40.9%) |
| `src/archive.cpp` | 171 of 212 (80.7%) | 268 of 630 (42.5%) |
| `src/catalog.cpp` | 324 of 395 (82.0%) | 500 of 1,164 (43.0%) |
| `src/shelfstore.cpp` | 323 of 349 (92.6%) | 477 of 964 (49.5%) |
| **Total** | **866 of 1,005 (86.2%)** | **1,299 of 2,890 (44.9%)** |

Branch coverage is lower than line coverage because GCC counts the exception paths that Qt and libzim calls generate, and most of those only run when a file or the network fails in a way the journeys do not simulate.

For comparison, the ZimShelf 0.2.0 release ran four journeys and covered 835 of 1,005 lines (83.1%) and 1,241 of 2,890 branches (42.9%). The returning-reader journey and the extended catalogue checks (pagination, retry and partial downloads) account for the difference.
