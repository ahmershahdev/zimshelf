# Releases and packaging

ZimShelf releases use annotated `vMAJOR.MINOR.PATCH` tags. The tag and the CMake project version should match. Release notes and published Debian packages are listed in [GitHub Releases](https://github.com/ahmershahdev/zimshelf/releases).

## Debian package

Build and test on Debian 13. For package generation, install `dpkg-dev` and `file`, then run the following from the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cpack --config build/CPackConfig.cmake
```

CPack produces a `.deb` for the build architecture. Check the package version and architecture, install it with `sudo apt install ./zimshelf_<version>_<arch>.deb`, and open a local ZIM in a graphical session. See [Testing](Testing) for the integration journeys.

## Flatpak

The Flatpak manifest lives under `packaging/`. Use the [build instructions](https://github.com/ahmershahdev/zimshelf#build-and-install-the-flatpak) to build it locally against the SDK and base app listed in the manifest.
