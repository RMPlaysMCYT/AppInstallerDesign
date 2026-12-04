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