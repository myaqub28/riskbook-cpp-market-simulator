cmake_minimum_required(VERSION 3.20)

project(RiskBook
    VERSION 0.1.0
    DESCRIPTION "C++20 market microstructure, execution, and risk simulator"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(riskbook app/main.cpp)

target_include_directories(riskbook PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(riskbook PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()
