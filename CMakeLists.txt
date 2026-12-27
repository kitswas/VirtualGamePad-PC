cmake_minimum_required(VERSION 3.19)

set(APP_VERSION 0.5.0)
add_definitions(-DAPP_VERSION="${APP_VERSION}")

project("Virtual Gamepad PC" VERSION ${APP_VERSION} LANGUAGES CXX C)

# Build mode option: portable vs installable
# Portable: stores data alongside executable (default)
# Installable: stores data in standard OS locations (~/.config, %APPDATA%, etc.)
option(PORTABLE_BUILD "Create a portable build that stores data alongside executable" ON)
option(DEPLOY_QT "Deploy Qt libraries using qt_generate_deploy_app_script" ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Platform validation
if (NOT WIN32 AND NOT LINUX)
    message(FATAL_ERROR "This project only supports Windows and Linux")
endif()

# Add clang-format target for code formatting
find_program(CLANG_FORMAT "clang-format")
if(CLANG_FORMAT)
    # Get all source files
    file(GLOB_RECURSE ALL_SOURCE_FILES 
        "${CMAKE_SOURCE_DIR}/src/*.cpp"
        "${CMAKE_SOURCE_DIR}/src/*.hpp"
        "${CMAKE_SOURCE_DIR}/src/*.h"
    )
    
    add_custom_target(format
        COMMAND ${CLANG_FORMAT} -style=file -i ${ALL_SOURCE_FILES}
        COMMENT "Formatting source code with clang-format"
        VERBATIM
    )
    
    message(STATUS "clang-format found: ${CLANG_FORMAT}")
    message(STATUS "Format target added. Use 'cmake --build build --target format' to format the code.")
else()
    message(STATUS "clang-format not found. Format target not created.")
endif()

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(OpenSSFHardening)

# Platform-specific setup
if(WIN32)
    # Include CppWinRT setup for Windows
    include(CppWinRT)
elseif(LINUX)
    # Include Linux input dependencies
    include(LinuxInput)
endif()

add_subdirectory(VGP_Data_Exchange/C)

set(QR_CODE_GEN_SOURCES
    third-party-libs/QR-Code-generator/cpp/qrcodegen.cpp
    third-party-libs/QR-Code-generator/cpp/qrcodegen.hpp
)

add_library(QR_Code_Generator SHARED ${QR_CODE_GEN_SOURCES})

# Manifest file for the application
# This file is used to request permissions on Windows
SET(APP_MANIFEST_FILE "${CMAKE_SOURCE_DIR}/res/VGamepadPC.exe.manifest")

# Add project files sorted in alphabetical order
set(PROJECT_SOURCES
    res/icons.qrc
    src/appdir.hpp
    src/cli/command_line.cpp
    src/cli/command_line.hpp
    src/main.cpp
    src/networking/connection_metrics.cpp
    src/networking/connection_metrics.hpp
    src/networking/executor.cpp
    src/networking/executor.hpp
    src/networking/server.cpp
    src/networking/server.hpp
    src/networking/server.ui
    src/platform/logging.cpp
    src/platform/logging.hpp
    src/platform/network_rtt.cpp
    src/platform/network_rtt.hpp
    src/settings/gamepad_types.hpp
    src/settings/input_keys.hpp
    src/settings/key_labels.cpp
    src/settings/key_labels.hpp
    src/settings/settings.hpp
    src/settings/settings_session.cpp
    src/settings/settings_session.hpp
    src/settings/settings_singleton.cpp
    src/settings/settings_singleton.hpp
    src/settings/keymap_profile.hpp
    src/settings/keymap_profile.cpp
    src/simulation/gamepadSim.hpp
    src/simulation/keyboardSim.hpp
    src/simulation/mouseSim.hpp
    src/ui/about.cpp
    src/ui/about.hpp
    src/ui/about.ui
    src/ui/badge.cpp
    src/ui/badge.hpp
    src/ui/buttoninputbox.cpp
    src/ui/buttoninputbox.hpp
    src/ui/connectionstatuspanel.cpp
    src/ui/connectionstatuspanel.hpp
    src/ui/connectionstatuspanel.ui
    src/ui/mainmenu.cpp
    src/ui/mainmenu.hpp
    src/ui/mainmenu.ui
    src/ui/mainwindow.cpp
    src/ui/mainwindow.hpp
    src/ui/mainwindow.ui
    src/ui/preferences.cpp
    src/ui/preferences.hpp
    src/ui/preferences.ui
)

# Platform-specific simulation sources
if(WIN32)
    list(APPEND PROJECT_SOURCES
        src/platform/windows/console.cpp
        src/platform/windows/console.hpp
        src/simulation/windows/gamepadSim.cpp
        src/simulation/windows/keyboardSim.cpp
        src/simulation/windows/mouseSim.cpp
    )
elseif(LINUX)
    list(APPEND PROJECT_SOURCES
        src/simulation/linux/gamepadSim.cpp
        src/simulation/linux/keyboardSim.cpp
        src/simulation/linux/mouseSim.cpp
    )
endif()

qt_add_executable(VGamepadPC
    ${PROJECT_SOURCES}
)

target_link_libraries(VGamepadPC PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
    Data_Exchange
    QR_Code_Generator
)

target_include_directories(VGamepadPC PRIVATE
    src
    VGP_Data_Exchange/C
    third-party-libs/QR-Code-generator/cpp
)

# Define portable build mode
if(PORTABLE_BUILD)
    target_compile_definitions(VGamepadPC PRIVATE PORTABLE_BUILD=1)
    message(STATUS "Building in PORTABLE mode - data stored alongside executable")
else()
    message(STATUS "Building in INSTALLABLE mode - data stored in standard OS locations")
endif()

# Platform-specific linking and include directories
if(WIN32)
    target_link_libraries(VGamepadPC PRIVATE
        cppwinrt
        WindowsApp
    )
elseif(LINUX)
    target_link_libraries(VGamepadPC PRIVATE
        ${UINPUT_LIBRARIES}
    )
    target_include_directories(VGamepadPC PRIVATE
        ${UINPUT_INCLUDE_DIRS}
    )
    if(LIBXKBCOMMON_FOUND)
        target_link_libraries(VGamepadPC PRIVATE
            PkgConfig::LIBXKBCOMMON
        )
        target_compile_definitions(VGamepadPC PRIVATE HAVE_XKBCOMMON=1)
    endif()
endif()

# Apply hardening
openssf_harden_target(VGamepadPC)

set_target_properties(VGamepadPC PROPERTIES
    WIN32_EXECUTABLE TRUE
)

install(TARGETS VGamepadPC QR_Code_Generator
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Platform-specific resources/tools
if(WIN32)
    # Manifest file for the application
    # This file is used to request permissions on Windows
    SET(APP_MANIFEST_FILE "${CMAKE_SOURCE_DIR}/res/VGamepadPC.exe.manifest")

    # Windows deployment tool
    if(NOT DEFINED WINDEPLOYQT_EXECUTABLE)
        # Find the windeployqt executable in the Qt installation path
        # This is typically located in the bin directory of the Qt installation
        # Adjust the path based on your Qt installation
        find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS ${CMAKE_PREFIX_PATH}/bin)
    endif()
    if(WINDEPLOYQT_EXECUTABLE)
        message(STATUS "Found windeployqt: ${WINDEPLOYQT_EXECUTABLE}")
    endif()
endif()

# Platform-specific installation
if(WIN32)
    install(FILES "${APP_MANIFEST_FILE}" 
        DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )

elseif(LINUX)
    # https://cmake.org/cmake/help/latest/prop_tgt/INSTALL_RPATH.html
    set_target_properties(VGamepadPC PROPERTIES
        INSTALL_RPATH_USE_LINK_PATH TRUE
        INSTALL_RPATH "$ORIGIN/../lib"
        BUILD_WITH_INSTALL_RPATH FALSE
    )

    install(FILES "${CMAKE_SOURCE_DIR}/res/VGamepadPC.desktop"
        DESTINATION "share/applications"
        RENAME "io.github.kitswas.VirtualGamePad-PC.desktop"
    )
    install(FILES "${CMAKE_SOURCE_DIR}/res/logos/SquareIcon.png"
        DESTINATION "share/icons/hicolor/256x256/apps"
        RENAME "io.github.kitswas.VirtualGamePad-PC.png"
    )
    install(FILES "${CMAKE_SOURCE_DIR}/res/flatpak/io.github.kitswas.VirtualGamePad-PC.metainfo.xml"
        DESTINATION "share/metainfo"
    )
endif()

if(DEPLOY_QT)
    # Qt's cross-platform deploy API (runs windeployqt on Windows)
    qt_generate_deploy_app_script(
        TARGET VGamepadPC
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    # Qt's deploy script rejects relative prefixes (e.g. --prefix dist)
    install(CODE "
        if(NOT IS_ABSOLUTE \"\${CMAKE_INSTALL_PREFIX}\")
            file(REAL_PATH \"\${CMAKE_INSTALL_PREFIX}\" CMAKE_INSTALL_PREFIX)
        endif()
    ")
    install(SCRIPT ${deploy_script})
endif()

# Platform-specific post-build steps
if(WIN32)
    # On Windows, we need to copy the DLLs to the output directory using windeployqt
    # This is done by adding a custom command as a post-build step
    # The CMake Cache variable WINDEPLOYQT_EXECUTABLE should contain the path to windeployqt
    add_custom_command(
        TARGET VGamepadPC POST_BUILD
        COMMAND ${WINDEPLOYQT_EXECUTABLE} $<TARGET_FILE:VGamepadPC>
        COMMENT "Running windeployqt to copy Qt dependencies to output directory"
        VERBATIM
    )

    # Configure the executable to use the manifest
    # Just place the manifest in the output directory and Windows will use it
    add_custom_command(
        TARGET VGamepadPC POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${APP_MANIFEST_FILE}
            $<TARGET_FILE_DIR:VGamepadPC>/VGamepadPC.exe.manifest
        COMMENT "Copying manifest file to output directory"
        VERBATIM
    )
endif()
