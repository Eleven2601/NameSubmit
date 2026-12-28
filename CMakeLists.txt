cmake_minimum_required(VERSION 4.4)
project(NameSubmit C RC)

set(CMAKE_C_STANDARD 23)

if (MSVC)
    add_compile_options(/utf-8)
endif ()

add_executable(NameSubmit WIN32 main.c resource.rc)

target_link_libraries(NameSubmit PRIVATE user32 gdi32 ole32 oleaut32)
