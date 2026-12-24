cmake_minimum_required(VERSION 3.20)
project(optional LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(optional main.cpp optional.hpp)

if(MSVC)
    target_compile_options(optional PRIVATE /W4 /permissive-)
else()
    target_compile_options(optional PRIVATE -Wall -Wextra)
endif()
