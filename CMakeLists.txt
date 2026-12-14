cmake_minimum_required(VERSION 3.16)

project(Lab03Comparison LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(lab03
    cpp/main.cpp
    cpp/task1.cpp
)

target_link_libraries(lab03 PRIVATE Threads::Threads)

add_executable(lab03_task2
    cpp/task2.cpp
)

target_link_libraries(lab03_task2 PRIVATE Threads::Threads)

add_executable(lab03_task3
    cpp/task3.cpp
)

target_link_libraries(lab03_task3 PRIVATE Threads::Threads)

add_executable(lab03_task4
    cpp/task4.cpp
)

target_link_libraries(lab03_task4 PRIVATE Threads::Threads)
