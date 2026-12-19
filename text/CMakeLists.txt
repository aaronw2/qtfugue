# tf, TinyFugue's engine in a terminal: C only, without Qt.
# SPDX-License-Identifier: GPL-3.0-or-later
find_package(PkgConfig REQUIRED)
pkg_check_modules(PCRE2 REQUIRED IMPORTED_TARGET libpcre2-8)

option(TF_SSL "SSL connections in the terminal program (OpenSSL)" ON)
option(TF_CORE "Let the terminal program dump core, for debugging" OFF)
if(TF_SSL)
    find_package(OpenSSL QUIET)
    if(NOT OPENSSL_FOUND)
        message(STATUS "OpenSSL not found: building tf without SSL")
    endif()
endif()

add_executable(tf ${TF_ENGINE_SOURCES}
    frontend.c net.c output.c signals.c tfregex.c tty.c)
target_include_directories(tf BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/engine)
# build/tf, with tf's macro library beside it (qtfugue puts it there too)
set_target_properties(tf PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
if(APPLE OR FRONTEND STREQUAL "text")
    add_custom_command(TARGET tf POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${PROJECT_SOURCE_DIR}/tf-lib $<TARGET_FILE_DIR:tf>/tf-lib
        COMMENT "Copying tf-lib next to tf")
endif()
set(TF_LIBDIR "${CMAKE_INSTALL_FULL_DATADIR}/qtfugue/tf-lib")
target_compile_definitions(tf PRIVATE DEFAULT_TFLIBD="${TF_LIBDIR}" UNAME="${CMAKE_SYSTEM}")
target_link_libraries(tf PRIVATE PkgConfig::PCRE2 m)
if(OPENSSL_FOUND AND TF_SSL)
    target_compile_definitions(tf PRIVATE HAVE_SSL=1)
    target_link_libraries(tf PRIVATE OpenSSL::SSL OpenSSL::Crypto)
endif()
if(ZLIB_FOUND)
    target_compile_definitions(tf PRIVATE HAVE_MCCP=1)
    target_link_libraries(tf PRIVATE ZLIB::ZLIB)
endif()
if(TF_CORE)
    target_compile_definitions(tf PRIVATE DISABLE_CORE=0)
endif()
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    # see engine/CMakeLists.txt
    target_compile_options(tf PRIVATE -Wall -Wextra -Wno-unused-parameter
        -Wno-missing-field-initializers -Wno-sign-compare)
endif()

install(TARGETS tf RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES tf.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
if(APPLE OR FRONTEND STREQUAL "text")	# else qtfugue installs it
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/tf-lib DESTINATION ${CMAKE_INSTALL_DATADIR}/qtfugue)
endif()
install(FILES README CHANGES ${PROJECT_SOURCE_DIR}/CREDITS
    ${PROJECT_SOURCE_DIR}/docs/example.tfrc
    DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/tf)

# drives tf in a pseudo-terminal; needs Python with pyte and wcwidth
if(QTFUGUE_BUILD_TESTS)
    find_program(TF_TEST_PYTHON NAMES python3)
    if(TF_TEST_PYTHON)
        execute_process(COMMAND ${TF_TEST_PYTHON} -c "import pyte, wcwidth"
            RESULT_VARIABLE TF_NO_PYTE OUTPUT_QUIET ERROR_QUIET)
    endif()
    if(TF_TEST_PYTHON)
        add_test(NAME tf_net COMMAND ${TF_TEST_PYTHON}
            ${PROJECT_SOURCE_DIR}/tests/nettest.py $<TARGET_FILE:tf>
            ${PROJECT_SOURCE_DIR}/tf-lib)
        set_tests_properties(tf_net PROPERTIES TIMEOUT 300)
    endif()
    if(TF_TEST_PYTHON AND NOT TF_NO_PYTE)
        foreach(mode visual line)
            add_test(NAME tf_${mode} COMMAND ${TF_TEST_PYTHON}
                ${PROJECT_SOURCE_DIR}/tests/utf8test.py $<TARGET_FILE:tf>
                ${PROJECT_SOURCE_DIR}/tf-lib ${mode})
            set_tests_properties(tf_${mode} PROPERTIES TIMEOUT 120)
        endforeach()
    else()
        message(STATUS "Python's pyte and wcwidth not found: not testing tf")
    endif()
endif()
