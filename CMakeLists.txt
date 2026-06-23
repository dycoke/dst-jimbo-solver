cmake_minimum_required(VERSION 3.16)
project(balatro_solver_demo LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(balatro_cli balatro_cli.cpp)

if (MSVC)
  target_compile_options(balatro_cli PRIVATE /O2 /W4)
else()
  target_compile_options(balatro_cli PRIVATE -O3 -Wall -Wextra -pedantic)
endif()
