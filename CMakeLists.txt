cmake_minimum_required(VERSION 3.16)

project(sqlc C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(sqlc
    src/main.c
    src/token.c
    src/lexer.c
    src/parser.c
    src/ast.c
    src/semantic.c
    src/csv.c
    src/executor.c
)

target_include_directories(sqlc PRIVATE include)

if (MSVC)
    target_compile_options(sqlc PRIVATE /W4)
else()
    target_compile_options(sqlc PRIVATE -Wall -Wextra -Wpedantic)
endif()
