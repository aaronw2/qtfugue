# QtFugue and tf - TinyFugue's engine with a Qt window, or in a terminal
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)
project(QtFugue VERSION 0.5.0 DESCRIPTION "TinyFugue with a Qt interface"
    LANGUAGES C)

# ---- what to build ----
set(FRONTEND "qt" CACHE STRING
    "The programs to build: qt (qtfugue), text (tf, for a terminal) or both")
set_property(CACHE FRONTEND PROPERTY STRINGS qt text both)
if(NOT FRONTEND MATCHES "^(qt|text|both)$")
    message(FATAL_ERROR "FRONTEND is \"${FRONTEND}\": it must be qt, text or both")
endif()
if(WIN32 AND NOT FRONTEND STREQUAL "qt")
    message(FATAL_ERROR "The terminal program needs a POSIX system: use FRONTEND=qt on Windows")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
include(GNUInstallDirs)

option(QTFUGUE_BUILD_TESTS "Build the tests" ON)
if(QTFUGUE_BUILD_TESTS)
    enable_testing()
endif()

# zlib, optional: MCCP compression, in both programs
find_package(ZLIB QUIET)

# tf-lib/tf-help.idx says where each topic is in tf-lib/tf-help: after a
# change to tf-help, "cmake --build build --target helpindex" updates it
add_executable(makehelp EXCLUDE_FROM_ALL tools/makehelp.c)
add_custom_target(helpindex COMMAND makehelp < ${PROJECT_SOURCE_DIR}/tf-lib/tf-help
    > ${PROJECT_SOURCE_DIR}/tf-lib/tf-help.idx VERBATIM)

# the engine's sources that both programs share
set(TF_ENGINE_SOURCES
    attr command dstring expand expr help history keyboard macro main malloc
    pattern process screen search socket status tfio utf8 util variable world xterm)
list(TRANSFORM TF_ENGINE_SOURCES REPLACE "(.+)" "${PROJECT_SOURCE_DIR}/engine/\\1.c")

if(NOT FRONTEND STREQUAL "qt")
    add_subdirectory(text)
endif()
if(NOT FRONTEND STREQUAL "text")
    include(cmake/qtfugue.cmake)
endif()
