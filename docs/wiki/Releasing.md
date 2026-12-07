# Releases and packaging

ZimShelf releases use annotated `vMAJOR.MINOR.PATCH` tags in the public repository. The tag and the CMake project version should match.

On Debian 13, build and test the project, then run `cpack --config build/CPackConfig.cmake`. The build produces a `.deb` for the active architecture. On a machine with a graphical session, install it with `sudo apt install ./zimshelf_<version>_<arch>.deb` and open your local ZIM with the installed app.

The Flatpak manifest lives under `packaging/`. Use the [build instructions](https://github.com/ahmershahdev/zimshelf#build-and-install-the-flatpak) to build it locally against the SDK and base app listed in the manifest.
