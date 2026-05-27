cmake_minimum_required(VERSION 3.20)
project(MultiWindowSandbox LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(MultiWindowSandbox WIN32
    src/ball.cpp
    src/config.cpp
    src/domain.cpp
    src/main.cpp
    src/math_utils.cpp
    src/physics.cpp
    src/render.cpp
    src/window.cpp
)

target_compile_definitions(MultiWindowSandbox PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0A00
)

if (MSVC)
    target_compile_options(MultiWindowSandbox PRIVATE /W4 /permissive-)
endif()

target_link_libraries(MultiWindowSandbox PRIVATE user32 gdi32)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/mwsconfig.ini ${CMAKE_CURRENT_BINARY_DIR}/mwsconfig.ini COPYONLY)

add_custom_command(TARGET MultiWindowSandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/mwsconfig.ini
        $<TARGET_FILE_DIR:MultiWindowSandbox>/mwsconfig.ini
)
