cmake_minimum_required(VERSION 3.20)
project(kicad-open-poc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(kicad-open-poc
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