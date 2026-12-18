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

add_subdirectory(engine)
