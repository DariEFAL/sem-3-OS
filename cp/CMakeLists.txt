cmake_minimum_required(VERSION 3.10)
project(dag_scheduler C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_compile_definitions(_POSIX_C_SOURCE=200809L)
add_compile_options(-O2 -Wall -Wextra -Wpedantic)

find_package(Threads REQUIRED)

add_executable(scheduler
    main.c
    parser.c
    validator.c
    runner.c
)

target_link_libraries(scheduler PRIVATE Threads::Threads)