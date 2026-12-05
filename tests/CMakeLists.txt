cmake_minimum_required(VERSION 3.21)
project(RMInstallerBackendTests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Test)
find_package(LibArchive REQUIRED)
enable_testing()
add_library(installer_core STATIC
    ../backend/filesystem.cpp
    ../backend/packageconfig.cpp
    ../backend/manifest.cpp
    ../backend/archive.cpp
)
target_link_libraries(installer_core PUBLIC Qt6::Core LibArchive::LibArchive)
foreach(name IN ITEMS manifest filesystem installation)
    add_executable(test_${name} test_${name}.cpp)
    target_link_libraries(test_${name} PRIVATE installer_core Qt6::Test)
    add_test(NAME ${name} COMMAND test_${name})
endforeach()
target_compile_definitions(test_manifest PRIVATE TEST_CONFIG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../configs/addons-maker.json")
if(WIN32 AND (VCPKG_TARGET_TRIPLET STREQUAL "x64-windows-static-md" OR
              VCPKG_TARGET_TRIPLET STREQUAL "x64-windows-static"))
    target_compile_definitions(installer_core PUBLIC LIBARCHIVE_STATIC)
endif()
if(MSVC)
    target_compile_options(installer_core PRIVATE /utf-8)
endif()
