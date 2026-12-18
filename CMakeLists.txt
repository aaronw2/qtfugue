# QtFugue - TinyFugue's engine with a Qt user interface
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)
project(QtFugue VERSION 0.1.0 DESCRIPTION "TinyFugue with a Qt interface"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)

# Qt 6.4 is the oldest supported version; don't use newer APIs.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network)
qt_standard_project_setup()

# ---- PCRE2 (8-bit): system package, CMake package, or pkg-config ----
find_package(PCRE2 CONFIG QUIET COMPONENTS 8BIT)
if(TARGET PCRE2::8BIT)
    set(QTFUGUE_PCRE2 PCRE2::8BIT)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PCRE2 IMPORTED_TARGET libpcre2-8)
    endif()
    if(TARGET PkgConfig::PCRE2)
        set(QTFUGUE_PCRE2 PkgConfig::PCRE2)
    else()
        message(FATAL_ERROR "PCRE2 (libpcre2-8) not found: install its development package "
            "(Linux: pcre2-devel / libpcre2-dev; macOS: brew install pcre2; "
            "Windows: vcpkg install pcre2)")
    endif()
endif()

# ---- zlib, optional: MCCP compression ----
find_package(ZLIB QUIET)

# ---- Hunspell, optional: spell checking in the input box ----
option(QTFUGUE_SPELLING "Check spelling with Hunspell, when it is found" ON)
set(QTFUGUE_HUNSPELL 0)
if(QTFUGUE_SPELLING)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(HUNSPELL IMPORTED_TARGET hunspell)
    endif()
    if(TARGET PkgConfig::HUNSPELL)
        set(QTFUGUE_HUNSPELL 1)
    else()
        message(STATUS "Hunspell not found: building without spell checking")
    endif()
endif()

add_subdirectory(engine)

# ---- the application ----
# everything but main(), shared by the program and the tests
qt_add_library(qtfugue_app STATIC
    src/engine/engine.cpp src/engine/engine.h src/engine/styledline.h
    src/core/commandbutton.cpp src/core/commandbutton.h
    src/core/highlightrule.cpp src/core/highlightrule.h
    src/core/inputformat.cpp src/core/inputformat.h
    src/core/inputhistory.cpp src/core/inputhistory.h
    src/core/links.cpp src/core/links.h
    src/core/scrollback.cpp src/core/scrollback.h
    src/core/spellchecker.cpp src/core/spellchecker.h
    src/core/tfrc.cpp src/core/tfrc.h
    src/ui/buttonsdialog.cpp src/ui/buttonsdialog.h
    src/ui/colorbutton.cpp src/ui/colorbutton.h
    src/ui/highlightdialog.cpp src/ui/highlightdialog.h
    src/ui/inputformatsdialog.cpp src/ui/inputformatsdialog.h
    src/ui/mainwindow.cpp src/ui/mainwindow.h
    src/ui/searchbar.cpp src/ui/searchbar.h
    src/ui/spelling.cpp src/ui/spelling.h
    src/ui/tfstyle.cpp src/ui/tfstyle.h
    src/ui/worldtab.cpp src/ui/worldtab.h)
target_include_directories(qtfugue_app PUBLIC src)
target_compile_definitions(qtfugue_app PUBLIC QTFUGUE_VERSION="${PROJECT_VERSION}"
    QTFUGUE_HUNSPELL=${QTFUGUE_HUNSPELL})
target_link_libraries(qtfugue_app PUBLIC tfengine Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)
if(QTFUGUE_HUNSPELL)
    target_link_libraries(qtfugue_app PRIVATE PkgConfig::HUNSPELL)
endif()

qt_add_executable(qtfugue src/main.cpp)
target_link_libraries(qtfugue PRIVATE qtfugue_app)
set_target_properties(qtfugue PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_BUNDLE_NAME QtFugue
    MACOSX_BUNDLE_GUI_IDENTIFIER org.qtfugue.QtFugue)

# tf's macro library goes next to the program (in the bundle on macOS)
if(APPLE)
    set(QTFUGUE_LIBDIR_BUILD "$<TARGET_BUNDLE_CONTENT_DIR:qtfugue>/Resources/tf-lib")
else()
    set(QTFUGUE_LIBDIR_BUILD "$<TARGET_FILE_DIR:qtfugue>/tf-lib")
endif()
add_custom_command(TARGET qtfugue POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/tf-lib ${QTFUGUE_LIBDIR_BUILD}
    COMMENT "Copying tf-lib next to qtfugue")

include(GNUInstallDirs)
install(TARGETS qtfugue BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(NOT APPLE)
    install(DIRECTORY tf-lib DESTINATION ${CMAKE_INSTALL_DATADIR}/qtfugue)
endif()

# ---- tests ----
option(QTFUGUE_BUILD_TESTS "Build the tests" ON)
if(QTFUGUE_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(test_engine tests/test_engine.cpp)
    target_compile_definitions(test_engine PRIVATE TF_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tf-lib")
    target_link_libraries(test_engine PRIVATE qtfugue_app Qt6::Test)
    add_test(NAME engine COMMAND test_engine)
    qt_add_executable(test_core tests/test_core.cpp)
    target_link_libraries(test_core PRIVATE qtfugue_app Qt6::Test)
    add_test(NAME core COMMAND test_core)
    set_tests_properties(core PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    set_tests_properties(engine PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
endif()
if(QTFUGUE_BUILD_TESTS)
    qt_add_executable(test_gui tests/test_gui.cpp)
    target_compile_definitions(test_gui PRIVATE TF_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tf-lib")
    target_link_libraries(test_gui PRIVATE qtfugue_app Qt6::Test)
    add_test(NAME gui COMMAND test_gui)
    set_tests_properties(gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
endif()
