# TinyFugue's engine as a C library for the Qt front end.  (text/ compiles
# the shared sources for the terminal program.)
# SPDX-License-Identifier: GPL-3.0-or-later
add_library(tfengine STATIC ${TF_ENGINE_SOURCES}
    output.c signals.c socket.c qt/tfregex.cpp tfregex.h)
target_include_directories(tfengine BEFORE PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/qt ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(tfengine PRIVATE QTFUGUE_VERSION="${PROJECT_VERSION}")
# regular expressions: Qt's (qt/tfregex.cpp), in place of PCRE2
target_link_libraries(tfengine PUBLIC Qt6::Core)
if(ZLIB_FOUND)
    target_compile_definitions(tfengine PRIVATE HAVE_ZLIB_H=1 HAVE_LIBZ=1)
    target_link_libraries(tfengine PUBLIC ZLIB::ZLIB)
endif()
if(NOT WIN32)
    target_link_libraries(tfengine PUBLIC m)
endif()
if(MSVC)
    # POSIX names (strdup, fileno, ...) and the C library's "unsafe"
    # functions are what tf is written with
    target_compile_definitions(tfengine PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    # all of -Wall -Wextra but three of tf's deliberate habits: callbacks
    # that ignore some arguments, partly initialized tables, and int
    # lengths compared with sizes
    target_compile_options(tfengine PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Wno-unused-parameter
            -Wno-missing-field-initializers -Wno-sign-compare>)
endif()
# plain C: nothing for Qt's code generators (qt_standard_project_setup turns
# them on for every target)
set_target_properties(tfengine PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
