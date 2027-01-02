# QtFugue, the program with a Qt window.
# SPDX-License-Identifier: GPL-3.0-or-later
enable_language(CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 6.4 is the oldest supported version; don't use newer APIs.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network)
qt_standard_project_setup()

# warnings for QtFugue's own C++ (the engine's C sets its own)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wall$<SEMICOLON>-Wextra>)
elseif(MSVC)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/W3>)
endif()

# ---- QtKeychain, optional: logins in the system's password manager ----
option(QTFUGUE_PASSWORD_MANAGER "Keep logins in the system's password manager (QtKeychain), when it is found" ON)
set(QTFUGUE_KEYCHAIN 0)
if(QTFUGUE_PASSWORD_MANAGER)
    find_package(Qt6Keychain CONFIG QUIET)
    if(TARGET Qt6Keychain::Qt6Keychain)
        set(QTFUGUE_KEYCHAIN 1)
    else()
        message(STATUS "QtKeychain (Qt 6) not found: building without the password manager")
    endif()
endif()

# Regular expressions are Qt's (engine/qt/tfregex.cpp): no PCRE2 needed.

# ---- Hunspell, optional: spell checking in the input box ----
option(QTFUGUE_SPELLING "Check spelling with Hunspell, when it is found" ON)
set(QTFUGUE_HUNSPELL 0)
if(QTFUGUE_SPELLING)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(HUNSPELL IMPORTED_TARGET hunspell)
    endif()
    if(TARGET PkgConfig::HUNSPELL)
        set(QTFUGUE_HUNSPELL_TARGET PkgConfig::HUNSPELL)
    else()
        # no pkg-config (Windows, vcpkg): look for the header and library
        find_path(HUNSPELL_INCLUDE_DIR hunspell/hunspell.h)
        find_library(HUNSPELL_LIBRARY NAMES hunspell-1.7 libhunspell-1.7 hunspell libhunspell)
        if(HUNSPELL_INCLUDE_DIR AND HUNSPELL_LIBRARY)
            add_library(qtfugue_hunspell UNKNOWN IMPORTED)
            set_target_properties(qtfugue_hunspell PROPERTIES
                IMPORTED_LOCATION "${HUNSPELL_LIBRARY}"
                INTERFACE_INCLUDE_DIRECTORIES "${HUNSPELL_INCLUDE_DIR}")
            set(QTFUGUE_HUNSPELL_TARGET qtfugue_hunspell)
        endif()
    endif()
    if(QTFUGUE_HUNSPELL_TARGET)
        set(QTFUGUE_HUNSPELL 1)
    else()
        message(STATUS "Hunspell not found: building without spell checking")
    endif()
endif()

# ---- Qt Multimedia, optional: sounds ----
option(QTFUGUE_SOUNDS "Play sounds with Qt Multimedia, when it is found" ON)
set(QTFUGUE_SOUND 0)
if(QTFUGUE_SOUNDS)
    find_package(Qt6Multimedia 6.4 QUIET)
    if(TARGET Qt6::Multimedia)
        set(QTFUGUE_SOUND 1)
    else()
        message(STATUS "Qt Multimedia not found: building without sounds (/play beeps)")
    endif()
endif()

add_subdirectory(engine)

# ---- the application ----
# everything but main(), shared by the program and the tests
qt_add_library(qtfugue_app STATIC
    src/engine/engine.cpp src/engine/engine.h src/engine/styledline.h
    src/core/certificatecheck.cpp src/core/certificatecheck.h
    src/core/commandbutton.cpp src/core/commandbutton.h
    src/core/commandmacro.cpp src/core/commandmacro.h
    src/core/dictionaryencoding.cpp src/core/dictionaryencoding.h
    src/core/dictionarydownload.cpp src/core/dictionarydownload.h
    src/core/highlightrule.cpp src/core/highlightrule.h
    src/core/inputformat.cpp src/core/inputformat.h
    src/core/inputhistory.cpp src/core/inputhistory.h
    src/core/issues.cpp src/core/issues.h
    src/core/links.cpp src/core/links.h
    src/core/passwordstore.cpp src/core/passwordstore.h
    src/core/paths.cpp src/core/paths.h
    src/core/scrollback.cpp src/core/scrollback.h
    src/core/spellchecker.cpp src/core/spellchecker.h
    src/core/tfhelp.cpp src/core/tfhelp.h
    src/core/updates.cpp src/core/updates.h
    src/core/watchfor.cpp src/core/watchfor.h
    src/core/tfrc.cpp src/core/tfrc.h
    src/core/worlddef.cpp src/core/worlddef.h
    src/ui/addworlddialog.cpp src/ui/addworlddialog.h
    src/ui/buttonsdialog.cpp src/ui/buttonsdialog.h
    src/ui/certificatedialog.cpp src/ui/certificatedialog.h
    src/ui/colorbutton.cpp src/ui/colorbutton.h
    src/ui/highlightdialog.cpp src/ui/highlightdialog.h
    src/ui/macrosdialog.cpp src/ui/macrosdialog.h
    src/ui/inputformatsdialog.cpp src/ui/inputformatsdialog.h
    src/ui/mainwindow.cpp src/ui/mainwindow.h
    src/ui/searchbar.cpp src/ui/searchbar.h
    src/ui/soundplayer.cpp src/ui/soundplayer.h
    src/ui/spelling.cpp src/ui/spelling.h
    src/ui/tfrceditor.cpp src/ui/tfrceditor.h
    src/ui/helpwindow.cpp src/ui/helpwindow.h
    src/ui/hotkeyedit.cpp src/ui/hotkeyedit.h
    src/ui/watchfordialog.cpp src/ui/watchfordialog.h
    src/ui/tfstyle.cpp src/ui/tfstyle.h
    src/ui/theme.cpp src/ui/theme.h
    src/ui/updatedialog.cpp src/ui/updatedialog.h
    src/ui/worldcombo.cpp src/ui/worldcombo.h
    src/ui/worldsdialog.cpp src/ui/worldsdialog.h
    src/ui/worldtab.cpp src/ui/worldtab.h)
target_include_directories(qtfugue_app PUBLIC src)
# Help > QtFugue Help and Scripting Guide show these
qt_add_resources(qtfugue_app "qtfugue_docs" PREFIX "/docs" BASE docs
    FILES docs/help.md docs/scripting.md)
# sounds to choose from without finding any first
qt_add_resources(qtfugue_app "qtfugue_sounds" PREFIX "/sounds" BASE sounds
    FILES sounds/paper.ogg sounds/psst.ogg sounds/sniffs.ogg)
qt_add_resources(qtfugue_app "qtfugue_icon" PREFIX "/icons" BASE packaging/desktop
    FILES packaging/desktop/qtfugue-128.png)
target_compile_definitions(qtfugue_app PUBLIC QTFUGUE_VERSION="${PROJECT_VERSION}"
    QTFUGUE_HUNSPELL=${QTFUGUE_HUNSPELL} QTFUGUE_KEYCHAIN=${QTFUGUE_KEYCHAIN}
    QTFUGUE_SOUND=${QTFUGUE_SOUND})
target_link_libraries(qtfugue_app PUBLIC tfengine Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)
if(QTFUGUE_HUNSPELL)
    target_link_libraries(qtfugue_app PRIVATE ${QTFUGUE_HUNSPELL_TARGET})
endif()
if(QTFUGUE_SOUND)
    target_link_libraries(qtfugue_app PRIVATE Qt6::Multimedia)
endif()
if(QTFUGUE_KEYCHAIN)
    target_link_libraries(qtfugue_app PRIVATE Qt6Keychain::Qt6Keychain)
endif()

qt_add_executable(qtfugue src/main.cpp)
target_link_libraries(qtfugue PRIVATE qtfugue_app)
set_target_properties(qtfugue PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_BUNDLE_NAME QtFugue
    MACOSX_BUNDLE_GUI_IDENTIFIER org.qtfugue.QtFugue
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_ICON_FILE qtfugue.icns
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/packaging/desktop/Info.plist.in)
if(APPLE)
    target_sources(qtfugue PRIVATE packaging/desktop/qtfugue.icns)
    set_source_files_properties(packaging/desktop/qtfugue.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources)
    # for Info.plist.in: an older macOS then says why it can't open it
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        set(QTFUGUE_MACOS_MINIMUM "
    <key>LSMinimumSystemVersion</key>
    <string>${CMAKE_OSX_DEPLOYMENT_TARGET}</string>")
    endif()
endif()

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

if(WIN32)
    # one folder: qtfugue.exe with tf-lib beside it (build.ps1 -Deploy adds
    # Qt's and the libraries' DLLs)
    install(TARGETS qtfugue RUNTIME DESTINATION .)
    install(DIRECTORY tf-lib DESTINATION .)
    install(FILES COPYING COPYING.tf CREDITS LICENSE.md README.md DESTINATION .)
    install(DIRECTORY docs/ DESTINATION docs)
else()
    install(TARGETS qtfugue BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    if(NOT APPLE)
        install(DIRECTORY tf-lib DESTINATION ${CMAKE_INSTALL_DATADIR}/qtfugue)
        install(FILES README.md docs/help.md docs/scripting.md docs/example.tfrc DESTINATION ${CMAKE_INSTALL_DOCDIR})
        # the desktop's menu
        install(FILES packaging/desktop/qtfugue.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
        set(icons ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
        install(FILES packaging/desktop/qtfugue.svg DESTINATION ${icons}/scalable/apps)
        foreach(size 48 128 256)
            install(FILES packaging/desktop/qtfugue-${size}.png
                DESTINATION ${icons}/${size}x${size}/apps RENAME qtfugue.png)
        endforeach()
    endif()
endif()

# ---- tests ----
if(QTFUGUE_BUILD_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    if(WIN32)	# what they print doesn't reach ctest there: to test_*.txt
        foreach(t test_engine test_core test_gui test_copies test_startup)
            set(QTFUGUE_${t}_LOG -o ${t}.txt,txt)
        endforeach()
    endif()
    qt_add_executable(test_engine tests/test_engine.cpp)
    target_compile_definitions(test_engine PRIVATE TF_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tf-lib")
    target_link_libraries(test_engine PRIVATE qtfugue_app Qt6::Test)
    add_test(NAME engine COMMAND test_engine ${QTFUGUE_test_engine_LOG})
    qt_add_executable(test_core tests/test_core.cpp)
    target_compile_definitions(test_core PRIVATE QTFUGUE_DOCS="${CMAKE_CURRENT_SOURCE_DIR}/docs")
    target_link_libraries(test_core PRIVATE qtfugue_app Qt6::Test)
    add_test(NAME core COMMAND test_core ${QTFUGUE_test_core_LOG})
    set_tests_properties(core PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    set_tests_properties(engine PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
endif()
if(QTFUGUE_BUILD_TESTS)
    qt_add_executable(test_gui tests/test_gui.cpp)
    target_compile_definitions(test_gui PRIVATE TF_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tf-lib")
    target_link_libraries(test_gui PRIVATE qtfugue_app Qt6::Test)
    add_test(NAME gui COMMAND test_gui ${QTFUGUE_test_gui_LOG})
    set_tests_properties(gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    # by itself: tf runs only once in a process, and another test has it run too
    add_test(NAME copies COMMAND test_gui anotherCopy ${QTFUGUE_test_copies_LOG})
    set_tests_properties(copies PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    qt_add_executable(test_startup tests/test_startup.cpp)
    target_compile_definitions(test_startup PRIVATE TF_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tf-lib")
    target_link_libraries(test_startup PRIVATE qtfugue_app Qt6::Test)
    add_test(NAME startup COMMAND test_startup ${QTFUGUE_test_startup_LOG})
    set_tests_properties(startup PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    # they share the settings of one test user: not two at once
    set_tests_properties(engine core gui copies startup PROPERTIES RESOURCE_LOCK settings)
endif()
