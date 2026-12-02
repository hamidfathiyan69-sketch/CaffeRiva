cmake_minimum_required(VERSION 3.16)

project(SaynaaOS
    VERSION 0.2.0
    DESCRIPTION "Saynaa OS v0.2.0 - Graphical Desktop C++20 Edition"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

set(SAYNAA_CORE_SOURCES
    src/hal/framebuffer.cpp
    src/hal/keyboard.cpp
    src/hal/memory.cpp
    src/hal/serial_timer.cpp
    src/fs/pathutil.cpp
    src/fs/vfs.cpp
    src/fs/devfs.cpp
    src/fs/ext2.cpp
    src/sys/process.cpp
    src/sys/syscall.cpp
    src/userspace/programs.cpp
    src/userspace/shell.cpp
    src/gui/canvas.cpp
    src/gui/desktop.cpp
    src/kernel.cpp
    src/platform/win32_window.cpp
)

add_library(saynaa_core STATIC ${SAYNAA_CORE_SOURCES})
target_include_directories(saynaa_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(saynaa_core PUBLIC Threads::Threads)

if(MSVC)
    target_compile_options(saynaa_core PUBLIC /W4 /utf-8 /EHsc /permissive-)
    target_compile_definitions(saynaa_core PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(saynaa_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    target_link_libraries(saynaa_core PUBLIC user32 gdi32 shell32)

    # Primary Win32 Desktop GUI Executable -> SaynaaOS.exe (no console window flash)
    add_executable(SaynaaOS WIN32
        src/main.cpp
        resources/saynaa.rc
    )
    target_compile_definitions(SaynaaOS PRIVATE SAYNAA_WIN32_SUBSYSTEM)
    target_link_libraries(SaynaaOS PRIVATE saynaa_core)

    # Secondary Console Executable -> SaynaaOS-cli.exe (for PowerShell / CMD / scripting)
    add_executable(SaynaaOS-cli src/main.cpp)
    target_link_libraries(SaynaaOS-cli PRIVATE saynaa_core)

    if(MINGW)
        target_link_options(SaynaaOS PRIVATE -static -static-libgcc -static-libstdc++)
        target_link_options(SaynaaOS-cli PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
else()
    add_executable(SaynaaOS src/main.cpp)
    target_link_libraries(SaynaaOS PRIVATE saynaa_core)
endif()

enable_testing()
add_executable(saynaa_tests tests/kernel_tests.cpp)
target_link_libraries(saynaa_tests PRIVATE saynaa_core)
add_test(NAME SaynaaKernelTests COMMAND saynaa_tests)
