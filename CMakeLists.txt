cmake_minimum_required(VERSION 3.16)
project(vmforge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_library(vmforge_core STATIC src/manager.cpp)
target_include_directories(vmforge_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(vmforge_core PRIVATE -Wall -Wextra)

include(CheckCXXSourceCompiles)
check_cxx_source_compiles("
    #include <filesystem>
    int main() { return std::filesystem::exists(\".\") ? 0 : 1; }
" FILESYSTEM_NO_LINK_NEEDED)
if(NOT FILESYSTEM_NO_LINK_NEEDED)
    target_link_libraries(vmforge_core PUBLIC stdc++fs)
endif()

add_executable(vmforge src/main.cpp)
target_compile_options(vmforge PRIVATE -Wall -Wextra)
target_link_libraries(vmforge PRIVATE vmforge_core)

enable_testing()
add_executable(vmforge_tests tests/test_vmforge.cpp)
target_compile_options(vmforge_tests PRIVATE -Wall -Wextra)
target_link_libraries(vmforge_tests PRIVATE vmforge_core)
add_test(NAME vmforge_tests COMMAND vmforge_tests)

option(BUILD_GUI "Build the Qt6 Widgets GUI frontend (vmforge-gui)" OFF)
if(BUILD_GUI)
    set(CMAKE_AUTOMOC ON)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    add_executable(vmforge-gui src/gui_main.cpp src/mainwindow.cpp src/mainwindow.hpp)
    target_compile_options(vmforge-gui PRIVATE -Wall -Wextra)
    target_link_libraries(vmforge-gui PRIVATE vmforge_core Qt6::Widgets)
endif()
