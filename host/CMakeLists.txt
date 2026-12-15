cmake_minimum_required(VERSION 3.13)

project(logicanalyzer_host C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

file(GLOB_RECURSE HOST_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/src/*.c
    ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp
)

add_executable(logicanalyzer_host ${HOST_SOURCES})

set(HOST_INCLUDE_DIRS ${CMAKE_CURRENT_LIST_DIR}/include)
file(GLOB_RECURSE HOST_INCLUDE_CHILDREN LIST_DIRECTORIES true CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/include/*
)
foreach(child ${HOST_INCLUDE_CHILDREN})
    if(IS_DIRECTORY ${child})
        list(APPEND HOST_INCLUDE_DIRS ${child})
    endif()
endforeach()

target_include_directories(logicanalyzer_host PRIVATE
    ${HOST_INCLUDE_DIRS}
    ${CMAKE_CURRENT_LIST_DIR}/../include
)

target_compile_options(logicanalyzer_host PRIVATE -Wall -Wextra)

target_link_libraries(logicanalyzer_host PRIVATE m)
