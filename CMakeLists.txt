cmake_minimum_required(VERSION 3.5)
project(edi C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

include_directories(${CMAKE_SOURCE_DIR}/include)

add_executable(edi
  src/main.c
  src/terminal.c
  src/input.c
  src/render.c
  src/rows.c
  src/abuf.c
  src/core.c
)

install(TARGETS edi DESTINATION bin)
