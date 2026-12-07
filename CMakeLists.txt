# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.21)
project(ZimShelf VERSION 0.2.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Concurrent Network Quick QuickControls2 WebEngineCore WebEngineQuick)
find_package(KF6Kirigami REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ZIM REQUIRED IMPORTED_TARGET libzim>=9)

qt_standard_project_setup(REQUIRES 6.8)
option(ZIMSHELF_BUILD_TESTS "Build the native integration checks" OFF)
option(ZIMSHELF_COVERAGE "Instrument the C++ sources with GCC coverage" OFF)

if(ZIMSHELF_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "ZIMSHELF_COVERAGE requires GCC")
    endif()
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

add_library(zimshelf_core STATIC src/archive.cpp src/archive.h src/catalog.cpp src/catalog.h
    src/shelfstore.cpp src/shelfstore.h)
target_compile_features(zimshelf_core PUBLIC cxx_std_17)
target_include_directories(zimshelf_core PUBLIC src)
target_link_libraries(zimshelf_core PUBLIC Qt6::Concurrent Qt6::Network Qt6::WebEngineCore PkgConfig::ZIM)

qt_add_executable(zimshelf src/main.cpp)
set_property(TARGET zimshelf PROPERTY QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")
target_compile_definitions(zimshelf PRIVATE ZIMSHELF_VERSION="${PROJECT_VERSION}")
target_link_libraries(zimshelf PRIVATE
    zimshelf_core Qt6::Quick Qt6::QuickControls2 Qt6::WebEngineQuick
)

# Shared Qt installations load QML plugins from their runtime modules.
get_target_property(qt_core_type Qt6::Core TYPE)
if(qt_core_type STREQUAL "SHARED_LIBRARY")
    set(qml_import_options NO_IMPORT_SCAN)
endif()
if(ZIMSHELF_COVERAGE)
    list(APPEND qml_import_options NO_CACHEGEN)
endif()

if(ZIMSHELF_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(CPACK_PACKAGE_NAME zimshelf)
    set(CPACK_PACKAGE_CONTACT "Syed Ahmer Shah <220040732+ahmershahdev@users.noreply.github.com>")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Read and organize ZIM archives offline")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/ahmershahdev/zimshelf")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "ca-certificates, qml6-module-org-kde-kirigami, qml6-module-qtqml-workerscript, qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-dialogs, qml6-module-qtquick-layouts, qml6-module-qtquick-window, qml6-module-qtwebengine")
    set(CPACK_GENERATOR DEB)
    include(CPack)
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
    install(FILES assets/zimshelf-logo.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
        RENAME ${desktop_id}.png)
endif()
