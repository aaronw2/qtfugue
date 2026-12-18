# TinyFugue's engine as a C library for the Qt front end.
# SPDX-License-Identifier: GPL-3.0-or-later
set(TF_ENGINE_SOURCES
    attr.c command.c dstring.c expand.c expr.c help.c history.c keyboard.c
    macro.c main.c malloc.c output.c pattern.c process.c search.c signals.c
    socket.c tfio.c tty.c util.c variable.c world.c)

add_library(tfengine STATIC ${TF_ENGINE_SOURCES})
# qt/ first: its tfconfig.h replaces the one configure writes
target_include_directories(tfengine BEFORE PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/qt ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(tfengine PUBLIC TF_QT=1)
target_link_libraries(tfengine PUBLIC ${QTFUGUE_PCRE2})
if(ZLIB_FOUND)
    target_compile_definitions(tfengine PRIVATE HAVE_ZLIB_H=1 HAVE_LIBZ=1)
    target_link_libraries(tfengine PUBLIC ZLIB::ZLIB)
endif()
if(NOT WIN32)
    target_link_libraries(tfengine PUBLIC m)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    # old K&R-era code: keep the noise down, but not real errors
    target_compile_options(tfengine PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-Wno-pointer-sign -Wno-unused-result>)
endif()
# plain C: nothing for Qt's code generators (qt_standard_project_setup turns
# them on for every target)
set_target_properties(tfengine PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
