cmake_minimum_required(VERSION 3.20)

project(chess C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(CHESS_ENABLE_SANITIZERS "Enable address and undefined sanitizers." OFF)

if(MSVC)
    add_compile_options(/W4 /WX)
else()
    add_compile_options(-Wall -Wextra -Werror)
endif()

add_library(chess_core
    src/board.c
    src/game.c
    src/moves.c
    src/pieces.c
)

target_include_directories(chess_core PUBLIC include)

if(CHESS_ENABLE_SANITIZERS AND NOT MSVC)
    target_compile_options(chess_core PUBLIC -fsanitize=address,undefined -g)
    target_link_options(chess_core PUBLIC -fsanitize=address,undefined)
endif()

add_executable(chess src/main.c)
target_link_libraries(chess PRIVATE chess_core)
