cmake_minimum_required(VERSION 3.16)

project(Framework LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Sql)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Sql)

add_library(framework INTERFACE)
add_library(IOTechi::Framework ALIAS framework)

target_include_directories(framework
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(framework
    INTERFACE
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Sql
)

add_executable(rdb_batch_example examples/rdb_batch_example.cpp)
target_link_libraries(rdb_batch_example PRIVATE IOTechi::Framework)
