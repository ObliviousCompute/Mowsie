cmake_minimum_required(VERSION 3.20)
project(ObliviousCore VERSION 0.40.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Threads REQUIRED)
add_library(Core STATIC
    Entropy/Field/Field.cpp
    Entropy/Prime/Prime.cpp
    Entropy/Quark/Quark.cpp
    Entropy/AntiMatter/AntiMatter.cpp
    Entropy/DarkMatter/DarkMatter.cpp
    Horizon/Verify.cpp
    Horizon/Trace/Trace.cpp
    Horizon/Capture/Capture.cpp
    Shard/Shard.cpp
    Occlusions/Amber.cpp
    Occlusions/Calcite.cpp
    Void/Void.cpp
    Void/Collapse.cpp
    Void/Singularity/Singularity.cpp
    Void/Strings/Strings.cpp)
target_include_directories(Core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR})
target_link_libraries(Core PUBLIC RelicHex Threads::Threads)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(Core PRIVATE -Wall -Wextra -Wconversion -Wshadow)
endif()
