cmake_minimum_required(VERSION 3.10)
project(os_lab6 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -O2")

find_package(PkgConfig REQUIRED)
pkg_check_modules(ZMQ REQUIRED libzmq)

include_directories(${ZMQ_INCLUDE_DIRS})

add_executable(master master.c)
target_link_libraries(master ${ZMQ_LIBRARIES} pthread)

add_executable(worker worker.c)
target_link_libraries(worker ${ZMQ_LIBRARIES} pthread)