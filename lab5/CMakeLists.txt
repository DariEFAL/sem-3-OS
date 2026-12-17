cmake_minimum_required(VERSION 3.10)
project(os_lab5 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Все готовые программы и .so библиотеки кладем прямо в корень папки build/
# ${CMAKE_BINARY_DIR} - это встроенная переменная CMake, хранящая полный путь к папке сборки
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Указываем папку с заголовочными файлами (contracts.h)
include_directories(src)

#Динамические библиотеки
add_library(1 SHARED src/realization1.c)
add_library(2 SHARED src/realization2.c)
#SHARED говорит CMake: «Сделай динамическую библиотеку, сам добавь флаг -fPIC, 
# скомпилируй с -shared и добавь системный префикс lib и расширение .so». В итоге получается lib1.so.

# Программа №1 (линковка с lib1.so на этапе компиляции)
add_executable(prog1 src/prog1.c)
target_link_libraries(prog1 PRIVATE 1)

# Программа №2 (динамическая загрузка во время исполнения)
#${CMAKE_DL_LIBS} - это встроенная системная переменная CMake, которая хранит имя библиотеки 
# для динамической загрузки кода в текущей операционной системе.
add_executable(prog2 src/prog2.c)
target_link_libraries(prog2 PRIVATE ${CMAKE_DL_LIBS})