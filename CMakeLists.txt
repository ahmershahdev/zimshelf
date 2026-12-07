# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.21)
project(ZimShelf VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Concurrent Network Quick QuickControls2 WebEngineQuick)
find_package(KF6Kirigami REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ZIM REQUIRED IMPORTED_TARGET libzim>=9)

qt_standard_project_setup(REQUIRES 6.8)
qt_add_executable(zimshelf src/main.cpp src/archive.cpp src/archive.h src/catalog.cpp src/catalog.h
    src/shelfstore.cpp src/shelfstore.h)
target_compile_features(zimshelf PRIVATE cxx_std_17)
target_link_libraries(zimshelf PRIVATE
    Qt6::Concurrent Qt6::Network Qt6::Quick Qt6::QuickControls2 Qt6::WebEngineQuick
    PkgConfig::ZIM
)

# Shared Qt installations load QML plugins from their runtime modules.
get_target_property(qt_core_type Qt6::Core TYPE)
if(qt_core_type STREQUAL "SHARED_LIBRARY")
    set(qml_import_options NO_IMPORT_SCAN)
endif()
qt_add_qml_module(zimshelf URI ZimShelf ${qml_import_options}
    QML_FILES qml/Main.qml qml/LibraryView.qml qml/CatalogView.qml qml/CollectionsView.qml
        qml/DownloadQueue.qml qml/StorageView.qml
        qml/ShelfButton.qml qml/ShelfScrollBar.qml qml/ShelfArtwork.qml
)
qt_add_resources(zimshelf assets PREFIX "/" FILES assets/reader.css assets/reader.js assets/zimshelf-logo.png)

install(TARGETS zimshelf RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/zimshelf)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(desktop_id io.github.ahmershahdev.zimshelf)
    target_compile_definitions(zimshelf PRIVATE ZIMSHELF_DESKTOP_ID="${desktop_id}")
    install(FILES packaging/${desktop_id}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/${desktop_id}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    install(FILES packaging/${desktop_id}.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages)
    install(FILES packaging/zimshelf-icon-256.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
        RENAME ${desktop_id}.png)
endif()
