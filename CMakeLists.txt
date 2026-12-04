cmake_minimum_required(VERSION 3.21)

project(AddonsMakerSetup LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
)

qt_standard_project_setup(REQUIRES 6.8)

# Installer executable

qt_add_executable(setup
    WIN32
    main_installer.cpp
)

# Uninstaller executable

qt_add_executable(uninstall
    WIN32
    main_uninstaller.cpp
)

target_link_libraries(setup PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

target_link_libraries(uninstall PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)


set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)



# Select the platform implementation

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
    message(FATAL_ERROR "Unsupported operating system")
endif()

# Shared backend library

add_library(installer_backend STATIC
    backend/manifest.h
    backend/manifest.cpp

    backend/platform/platform.h
    ${PLATFORM_SOURCE}
)

target_link_libraries(installer_backend PUBLIC
    Qt6::Core
)

target_include_directories(installer_backend PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/backend
)

# Connect to the installer and uninstaller

target_link_libraries(setup PRIVATE
    installer_backend
)

target_link_libraries(uninstall PRIVATE
    installer_backend
)

if(APPLE)
    set_target_properties(setup uninstall PROPERTIES
        MACOSX_BUNDLE TRUE
    )
endif()