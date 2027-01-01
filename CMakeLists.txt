cmake_minimum_required(VERSION 3.21)

project(ShutterSight
    VERSION 2.1.0
    DESCRIPTION "A free, private photo viewer - clean, lightweight, no tracking"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Qt 6 everywhere, except the 32-bit Windows build for low-end laptops:
# Qt 6 has no official 32-bit Windows binaries, so that one build uses
# Qt 5.15 (the code stays compatible with both).
# Network is used only by the manual "Check for updates" (GitHub API);
# it ships in Qt base, so every platform build already includes it.
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network)

# Warnings are treated as quality gates in CI, so keep the build clean.
if(MSVC)
    add_compile_options(/W4 /permissive-)
    # The .rc file carries the icon/version; letting MSVC also embed its
    # default manifest caused a duplicate-manifest link error in a sibling
    # project, so opt out proactively.
    add_link_options(/MANIFEST:NO)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(SHUTTERSIGHT_SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/ImageCanvas.cpp
    src/IconButton.cpp
    src/ImageLibrary.cpp
    src/Settings.cpp
    src/SettingsDialog.cpp
    src/Theme.cpp
    src/UpdateChecker.cpp
    assets/resources.qrc
)

if(WIN32)
    list(APPEND SHUTTERSIGHT_SOURCES packaging/app.rc)
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    qt_add_executable(shuttersight ${SHUTTERSIGHT_SOURCES})
else()
    add_executable(shuttersight ${SHUTTERSIGHT_SOURCES})
endif()

target_link_libraries(shuttersight PRIVATE Qt::Widgets Qt::Network)
if(UNIX AND NOT APPLE)
    # The Linux tarball bundles Qt under lib/ next to the binary; find it
    # relative to the executable so the package runs without a system Qt.
    set_target_properties(shuttersight PROPERTIES
        BUILD_RPATH "$ORIGIN/lib"
        INSTALL_RPATH "$ORIGIN/lib")
endif()
if(WIN32 AND QT_VERSION_MAJOR EQUAL 5)
    # Qt 5 GUI executables need the qtmain entry-point shim (WinMain ->
    # main); qt_add_executable wires this up automatically on Qt 6, but
    # plain add_executable does not, so the 32-bit build failed to link.
    target_link_libraries(shuttersight PRIVATE Qt5::WinMain)
endif()

set_target_properties(shuttersight PROPERTIES
    OUTPUT_NAME "ShutterSight"
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_BUNDLE_NAME "ShutterSight"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.makerxm800.shuttersight"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/Info.plist.in"
)

include(GNUInstallDirs)
install(TARGETS shuttersight
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(UNIX AND NOT APPLE)
    install(FILES packaging/shuttersight.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES assets/shuttersight.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()

option(SHUTTERSIGHT_BUILD_TESTS "Build the unit tests" ON)
if(SHUTTERSIGHT_BUILD_TESTS)
    enable_testing()
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    # Tests link the whole app (minus main) so startup, corrupt-file,
    # rapid-navigation, settings-popup and fullscreen regressions are
    # exercised in the real widgets, not only in pure helpers.
    set(SHUTTERSIGHT_TEST_SOURCES
        tests/test_shuttersight.cpp
        src/MainWindow.cpp
        src/ImageCanvas.cpp
        src/IconButton.cpp
        src/ImageLibrary.cpp
        src/Settings.cpp
        src/SettingsDialog.cpp
        src/Theme.cpp
        src/UpdateChecker.cpp
        assets/resources.qrc
    )
    if(QT_VERSION_MAJOR EQUAL 6)
        qt_add_executable(shuttersight_tests ${SHUTTERSIGHT_TEST_SOURCES})
    else()
        add_executable(shuttersight_tests ${SHUTTERSIGHT_TEST_SOURCES})
    endif()
    target_include_directories(shuttersight_tests PRIVATE src)
    target_link_libraries(shuttersight_tests PRIVATE Qt::Widgets Qt::Network Qt::Test)
    add_test(NAME shuttersight_tests COMMAND shuttersight_tests)
    set_tests_properties(shuttersight_tests PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
