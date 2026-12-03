cmake_minimum_required(VERSION 3.16)
project(vmforge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# --- Working CLI target -----------------------------------------------------
# Spawns `qemu-img` / `qemu-system-x86_64` as external processes — no QEMU
# development headers are needed to build vmforge itself, only std::filesystem.
add_executable(vmforge src/main.cpp)
target_compile_options(vmforge PRIVATE -Wall -Wextra)

# Older GCC/Clang need an explicit link against libstdc++fs for <filesystem>.
include(CheckCXXSourceCompiles)
check_cxx_source_compiles("
    #include <filesystem>
    int main() { return std::filesystem::exists(\".\") ? 0 : 1; }
" FILESYSTEM_NO_LINK_NEEDED)
if(NOT FILESYSTEM_NO_LINK_NEEDED)
    target_link_libraries(vmforge PRIVATE stdc++fs)
endif()

# --- GUI frontend (Qt) — not yet implemented ---------------------------------
# Build with: cmake -DBUILD_GUI=ON ..
# Qt is a real prerequisite here (not fetched), same as any normal Qt project:
# install qt6-base-dev (Linux), or Qt via the official installer / Homebrew.
# The CLI above is fully functional on its own and does not need Qt at all.
option(BUILD_GUI "Locate Qt6 Widgets and prepare the GUI frontend target" OFF)

if(BUILD_GUI)
    find_package(Qt6 COMPONENTS Widgets QUIET)
    if(Qt6_FOUND)
        message(STATUS "Qt6 found at ${Qt6_DIR}.")
    else()
        message(WARNING "Qt6 Widgets not found — install qt6-base-dev (or the Qt6 SDK) "
                         "to build the GUI target.")
    endif()
    message(STATUS "TODO: add a vmforge-gui target (src/gui_main.cpp, Qt Widgets),")
    message(STATUS "      reusing the VmConfig/create/start/snapshot logic in src/main.cpp")
    message(STATUS "      as a library behind a VM list view + a create/start toolbar.")
endif()
