# Testing and coverage

The Docker Compose suite runs four isolated user journeys. The reader uses the actual Qt window under Xvfb. Each journey creates fresh settings and its own copies of the test archives.

| Journey | Checks |
| --- | --- |
| Reader | Archive links, search, reader preferences, selection highlights and restart restoration |
| Curator | Collections, article order, notes, duplicate prevention, bookmarks and highlights |
| Librarian | Cross-archive search, language metadata, missing and invalid files, storage information |
| Downloader | HTTPS catalogue, duplicate request coalescing, progress, pause, resume and downloaded bytes |

Run `docker compose build reader`, then run `docker compose up --no-build`. The coverage service starts after all four journeys succeed. To begin with a new coverage store, set `ZIMSHELF_QA_BUILD_VOLUME` to a fresh Docker volume name before starting Compose.

Use `cmake -S . -B build -DZIMSHELF_BUILD_TESTS=ON -DZIMSHELF_COVERAGE=ON`, `cmake --build build`, and `ctest --test-dir build --output-on-failure` to run the checks directly on Linux. Run `python3 tests/coverage_report.py . build` for the C++ line and branch report. QML, HTML and platform code have separate verification paths and are outside the GCC coverage report.

The downloader journey uses a local HTTPS fixture with byte-range support. The Compose test containers have no external network access.

## ZimShelf 0.2.0 verification

All four journeys passed in separate network-isolated Debian 13 containers. GCC recorded 835 of 1,005 C++ lines covered (83.1%) and 1,241 of 2,890 branches (42.9%). The catalogue journey verified byte-for-byte download resumption against the local HTTPS fixture.
