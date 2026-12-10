cmake_minimum_required(VERSION 3.21)

project(AddonsMakerSetup
    VERSION 1.0.0
    LANGUAGES CXX
)

# ==========================================
# Project settings
# ==========================================

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(BUILD_INSTALLER "Build the installer" ON)
option(BUILD_UNINSTALLER "Build the uninstaller" ON)

option(USE_STATIC_RUNTIME "Use static MSVC runtime" OFF)
option(EMBED_PAYLOAD "Embed application payload" OFF)

if(NOT BUILD_INSTALLER AND NOT BUILD_UNINSTALLER)
    message(FATAL_ERROR "Enable at least one build target.")
endif()

if(EMBED_PAYLOAD AND NOT BUILD_INSTALLER)
    message(FATAL_ERROR "EMBED_PAYLOAD requires BUILD_INSTALLER=ON.")
endif()

# Only enable /MT when the Qt SDK and other libraries are compatible.
if(MSVC AND USE_STATIC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

# Catch common vcpkg/runtime configuration mistakes.
if(MSVC AND BUILD_INSTALLER)
    if(USE_STATIC_RUNTIME AND
       (VCPKG_TARGET_TRIPLET STREQUAL "x64-windows-static-md" OR
        VCPKG_TARGET_TRIPLET STREQUAL "x64-windows"))
        message(FATAL_ERROR
            "USE_STATIC_RUNTIME=ON requires a compatible static-CRT triplet.")
    elseif(NOT USE_STATIC_RUNTIME AND
           VCPKG_TARGET_TRIPLET STREQUAL "x64-windows-static")
        message(WARNING
            "x64-windows-static uses /MT. Verify the application and Qt SDK runtime settings.")
    endif()
endif()

set(QT_QML_OUTPUT_DIRECTORY
    "${CMAKE_BINARY_DIR}/qml"
)

# ==========================================
# Dependencies
# ==========================================

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    QuickDialogs2
    Concurrent
)

if(WIN32)
    enable_language(RC)
endif()



qt_standard_project_setup(REQUIRES 6.8)



# ==========================================
# Platform selection
# ==========================================



if(WIN32)

    set(PLATFORM_SOURCE
        backend/platform/windows.cpp
    )

elseif(APPLE)

    set(PLATFORM_SOURCE
        backend/platform/macos.cpp
    )

elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")

    set(PLATFORM_SOURCE
        backend/platform/linux.cpp
    )

else()

    message(FATAL_ERROR
        "Unsupported operating system"
    )

endif()

message(STATUS "Platform: ${CMAKE_SYSTEM_NAME}")
message(STATUS "Platform source: ${PLATFORM_SOURCE}")

# ==========================================
# Shared backend library
# ==========================================

add_library(rm_backend STATIC

    backend/packageconfig.h
    backend/packageconfig.cpp

    backend/filesystem.h
    backend/filesystem.cpp

    backend/manifest.h
    backend/manifest.cpp

    backend/installidentity.h
    backend/operationresult.h

    backend/platform/platform.h
    ${PLATFORM_SOURCE}
)

target_include_directories(rm_backend PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/backend
)

target_link_libraries(rm_backend PUBLIC
    Qt6::Core
    Qt6::Concurrent
)

if(MSVC)
    target_compile_options(rm_backend PRIVATE /utf-8)
endif()

# ==========================================
# Qt Design Studio Constants module
# ==========================================

set_source_files_properties(
    AppInstallerDesign/Constants.qml

    PROPERTIES
        QT_QML_SINGLETON_TYPE TRUE
        QT_RESOURCE_ALIAS Constants.qml
)

qt_add_qml_module(rm_constants
    STATIC

    URI AppInstallerDesign
    VERSION 1.0

    PLUGIN_TARGET rm_constantsplugin
    CLASS_NAME RmConstantsPlugin

    QML_FILES
        AppInstallerDesign/Constants.qml
)

target_link_libraries(rm_constants PRIVATE
    Qt6::Quick
)

# ==========================================
# Shared QML interface
# ==========================================

set(QML_CONTENT_FILES

    AppInstallerDesignContent/App.qml
    AppInstallerDesignContent/Screen01.ui.qml
    AppInstallerDesignContent/Screen02.ui.qml

    AppInstallerDesignContent/InstallerController.qml
    AppInstallerDesignContent/UninstallerController.qml
    AppInstallerDesignContent/UninstallerApp.qml
)

# Collect image and font resources

file(GLOB_RECURSE UI_ASSETS
    LIST_DIRECTORIES false
    CONFIGURE_DEPENDS

    "${CMAKE_CURRENT_SOURCE_DIR}/AppInstallerDesignContent/images/*"
    "${CMAKE_CURRENT_SOURCE_DIR}/AppInstallerDesignContent/fonts/*"
)

# Preserve relative resource paths

foreach(QML_FILE IN LISTS QML_CONTENT_FILES)

    get_filename_component(
        FILE_NAME "${QML_FILE}" NAME
    )

    set_source_files_properties(
        "${QML_FILE}"
        PROPERTIES QT_RESOURCE_ALIAS "${FILE_NAME}"
    )

endforeach()

foreach(ASSET IN LISTS UI_ASSETS)

    file(RELATIVE_PATH ASSET_PATH
        "${CMAKE_CURRENT_SOURCE_DIR}/AppInstallerDesignContent"
        "${ASSET}"
    )

    set_source_files_properties(
        "${ASSET}"
        PROPERTIES QT_RESOURCE_ALIAS "${ASSET_PATH}"
    )

endforeach()

qt_add_qml_module(rm_ui
    STATIC

    URI AppInstallerDesignContent
    VERSION 1.0

    PLUGIN_TARGET rm_uiplugin
    CLASS_NAME RmUiPlugin

    QML_FILES
        ${QML_CONTENT_FILES}

    RESOURCES
        ${UI_ASSETS}

    DEPENDENCIES
        AppInstallerDesign
)

target_link_libraries(rm_ui PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickDialogs2
    rm_constants
)

# ==========================================
# Common application libraries
# ==========================================

set(COMMON_LIBRARIES
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickDialogs2
    Qt6::Concurrent

    rm_backend
    rm_constantsplugin
    rm_uiplugin
)

# Embed each executable's Qt PNG resource and Windows PE icon.
# Run extrait.py before configuring a Windows build.
function(rm_embed_icon target icon_name)
    set(icon_png "${CMAKE_CURRENT_SOURCE_DIR}/${icon_name}.png")
    if(NOT EXISTS "${icon_png}")
        message(FATAL_ERROR "Missing branding PNG: ${icon_png}")
    endif()

    set_source_files_properties("${icon_png}" PROPERTIES
        QT_RESOURCE_ALIAS "${icon_name}.png"
    )
    qt_add_resources(${target} "${target}_branding"
        PREFIX "/icons"
        FILES "${icon_png}"
    )

    if(WIN32)
        set(icon_ico "${CMAKE_CURRENT_SOURCE_DIR}/${icon_name}.ico")
        if(NOT EXISTS "${icon_ico}")
            message(FATAL_ERROR "Missing ${icon_ico}. Run image_conv.py first (or copy the generated ICO files into the project root).")
        endif()

        # Generate an RC file with an absolute path; avoids working-directory
        # issues when Ninja invokes the resource compiler.
        set(icon_rc "${CMAKE_CURRENT_BINARY_DIR}/${target}-icon.rc")
        file(CONFIGURE OUTPUT "${icon_rc}"
            CONTENT "1 ICON \"@icon_ico@\"\n"
            @ONLY
        )
        set_property(SOURCE "${icon_rc}" APPEND PROPERTY
            OBJECT_DEPENDS "${icon_ico}"
        )
        target_sources(${target} PRIVATE "${icon_rc}")
    endif()
endfunction()

# ==========================================
# Installer executable
# ==========================================

if(BUILD_INSTALLER)

    # A project-local archive.h can shadow the libarchive public header.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/backend/archive.h")
        message(FATAL_ERROR "Rename or remove backend/archive.h: it shadows libarchive's public header.")
    endif()

    find_package(LibArchive REQUIRED)

    add_library(rm_archive STATIC
        backend/payloadarchive.h
        backend/archive.cpp
    )

    target_link_libraries(rm_archive PUBLIC
        rm_backend
        LibArchive::LibArchive
    )

    # libarchive's public headers use dllimport by default on Windows.
    if(WIN32 AND (VCPKG_TARGET_TRIPLET STREQUAL "x64-windows-static-md" OR
                  VCPKG_TARGET_TRIPLET STREQUAL "x64-windows-static"))
        target_compile_definitions(rm_archive PRIVATE LIBARCHIVE_STATIC)
    endif()

    qt_add_executable(setup

        main_installer.cpp

        backend/installer.h
        backend/installer.cpp
    )

    rm_embed_icon(setup Installer)

    target_link_libraries(setup PRIVATE
        ${COMMON_LIBRARIES}
        rm_archive
    )

    set_target_properties(setup PROPERTIES
        WIN32_EXECUTABLE TRUE
        MACOSX_BUNDLE TRUE
    )

    if(MSVC)
        target_compile_options(setup PRIVATE /utf-8)
        target_compile_options(rm_archive PRIVATE /utf-8)
    endif()
    if(EMBED_PAYLOAD)
        target_compile_definitions(setup PRIVATE RM_EMBED_PAYLOAD=1)
        set(PAYLOAD_FILE
            "${CMAKE_CURRENT_SOURCE_DIR}/payload/application.tar"
            CACHE FILEPATH "Archive to embed in setup"
        )

        get_filename_component(PAYLOAD_FILE_ABSOLUTE
            "${PAYLOAD_FILE}" ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}"
        )

        if(NOT EXISTS "${PAYLOAD_FILE_ABSOLUTE}" OR
           IS_DIRECTORY "${PAYLOAD_FILE_ABSOLUTE}")
            message(FATAL_ERROR
                "Application payload not found: ${PAYLOAD_FILE_ABSOLUTE}")
        endif()

        # Preserve the same runtime resource path for any input archive.
        set_source_files_properties("${PAYLOAD_FILE_ABSOLUTE}" PROPERTIES
            QT_RESOURCE_ALIAS "payload/application.tar"
        )

        set(PAYLOAD_INFO_FILE "${CMAKE_CURRENT_SOURCE_DIR}/payload/payload-info.json"
            CACHE FILEPATH "Payload size metadata")
        get_filename_component(PAYLOAD_INFO_ABSOLUTE "${PAYLOAD_INFO_FILE}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        if(NOT EXISTS "${PAYLOAD_INFO_ABSOLUTE}" OR IS_DIRECTORY "${PAYLOAD_INFO_ABSOLUTE}")
            message(FATAL_ERROR "Missing payload metadata: ${PAYLOAD_INFO_ABSOLUTE}")
        endif()
        set_source_files_properties("${PAYLOAD_INFO_ABSOLUTE}" PROPERTIES QT_RESOURCE_ALIAS "payload/payload-info.json")
        qt_add_resources(setup "payload_metadata" PREFIX "/" FILES "${PAYLOAD_INFO_ABSOLUTE}")
        qt_add_resources(setup "application_payload"
            BIG_RESOURCES
            OPTIONS --no-compress
            PREFIX "/"
            FILES "${PAYLOAD_FILE_ABSOLUTE}"
        )
    endif()

endif()

# ==========================================
# Uninstaller executable
# ==========================================

if(BUILD_UNINSTALLER)

    qt_add_executable(uninstall

        main_uninstaller.cpp

        backend/uninstaller.h
        backend/uninstaller.cpp
        helper/cleanup.cpp
        helper/cleanup.h
    )

    rm_embed_icon(uninstall Uninstaller)

    target_link_libraries(uninstall PRIVATE
        ${COMMON_LIBRARIES}
    )

    if(WIN32)
        target_link_libraries(uninstall PRIVATE user32)
    endif()

    set_target_properties(uninstall PROPERTIES
        WIN32_EXECUTABLE TRUE
        MACOSX_BUNDLE TRUE
    )

    if(MSVC)
        target_compile_options(uninstall PRIVATE /utf-8)
    endif()

endif()

# ==========================================
# Build summary
# ==========================================

message(STATUS "================================")
message(STATUS "RM Installer Framework")
message(STATUS "================================")
message(STATUS "Installer:      ${BUILD_INSTALLER}")
message(STATUS "Uninstaller:    ${BUILD_UNINSTALLER}")
message(STATUS "Static Runtime: ${USE_STATIC_RUNTIME}")
message(STATUS "Embed Payload:  ${EMBED_PAYLOAD}")
message(STATUS "Qt Version:     ${Qt6_VERSION}")
message(STATUS "Qt SDK:         ${Qt6_DIR}")
message(STATUS "Platform:       ${CMAKE_SYSTEM_NAME}")
message(STATUS "Build Type:     ${CMAKE_BUILD_TYPE}")
message(STATUS "vcpkg Triplet:  ${VCPKG_TARGET_TRIPLET}")
if(BUILD_INSTALLER AND EMBED_PAYLOAD)
    message(STATUS "Payload:       ${PAYLOAD_FILE_ABSOLUTE}")
endif()
message(STATUS "================================")
