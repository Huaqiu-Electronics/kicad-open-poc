cmake_minimum_required(VERSION 3.20)
project(kicad-open-poc VERSION 0.2.0 LANGUAGES CXX)

if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    # Link the MSVC runtime statically so the release executable runs on a
    # clean Windows machine without a separately installed VC redistributable.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_executable(kicad-open-poc
    src/editor.h
    src/main.cpp
    src/console.cpp
    src/project_resolver.cpp
    src/kicad_launcher.cpp
    src/window_detector.cpp
    src/editor_invoker.cpp
)

target_compile_definitions(kicad-open-poc PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(kicad-open-poc PRIVATE
    user32
    ole32
    oleaut32
    uuid
)

if(MSVC)
    target_compile_options(kicad-open-poc PRIVATE /W4 /utf-8 /permissive-)
else()
    target_compile_options(kicad-open-poc PRIVATE -Wall -Wextra -municode)
    target_link_options(kicad-open-poc PRIVATE -municode)
endif()