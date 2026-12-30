cmake_minimum_required(VERSION 3.20)
project(Mowsie VERSION 0.0.1 LANGUAGES CXX)
find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)
find_library(SODIUM_LIBRARY NAMES sodium libsodium libsodium.so.23 REQUIRED)
# Core links only to fundamental primitives, never the private identity or lifecycle implementation.
add_library(RelicHex STATIC Relic/Inlay/Hex/Hex.cpp)
target_compile_features(RelicHex PUBLIC cxx_std_20)
target_include_directories(RelicHex PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(RelicHex PUBLIC OpenSSL::Crypto ${SODIUM_LIBRARY})
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(RelicHex PRIVATE -Wall -Wextra -Wconversion -Wshadow)
endif()
add_subdirectory(Relic/Core Core)
add_library(RelicIdentity STATIC
  Relic/Shell/Refract/Refract.cpp Relic/Shell/Shard/Shard.cpp Relic/Shell/Focus/Focus.cpp Relic/Shell/Prism/Prism.cpp
  Relic/Inlay/Covet/Covet.cpp Relic/Inlay/Invoke/Invoke.cpp Relic/Inlay/Invoke/Records.cpp Relic/Inlay/Invoke/Glyph.cpp Relic/Inlay/Attune/Attune.cpp)
target_compile_features(RelicIdentity PUBLIC cxx_std_20)
target_include_directories(RelicIdentity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(RelicIdentity PUBLIC Core)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(RelicIdentity PRIVATE -Wall -Wextra -Wconversion -Wshadow)
endif()

# Android uses the exact same Relic targets, with its own Observer and no CLI.
if(ANDROID)
  return()
endif()

# Unicode display data is part of Lens, not the network protocol.
add_library(LensCells STATIC ObserverC++/Lens/Charms/Emoji.cpp)
target_compile_features(LensCells PUBLIC cxx_std_20)
target_include_directories(LensCells PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# The bare build-tree executable uses the same first-run seed as an install.
if(NOT CMAKE_CURRENT_BINARY_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  configure_file(Relic/Invoke Invoke COPYONLY)
endif()

# Single production executable.
add_executable(Mowsie
  ObserverC++/Interface/Interface.cpp
  ObserverC++/Session/Session.cpp
  ObserverC++/Crumb/Crumb.cpp
  ObserverC++/Lens/Clipboard/Clipboard.cpp
  ObserverC++/Prism/Prism.cpp
  ObserverC++/Lens/Charms/Charms.cpp
  ObserverC++/Relic/Relic.cpp
  ObserverC++/Core/Core.cpp
  ObserverC++/Lens/Render.cpp
  ObserverC++/Lens/Navigation.cpp
  ObserverC++/Lens/Input.cpp
  ObserverC++/Lens/Formatting.cpp
  ObserverC++/Shard/Shard.cpp)
target_include_directories(Mowsie PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Mowsie PRIVATE RelicIdentity LensCells)
target_compile_definitions(Mowsie PRIVATE MOWSIE_VERSION="${PROJECT_VERSION}")
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(Mowsie PRIVATE -Wall -Wextra -Wconversion -Wshadow)
endif()

# Keep headless builds independent of desktop libraries.
option(MOWSIE_BUILD_CLIPBOARD "Build the optional GTK 4 desktop clipboard companion" ON)
if(MOWSIE_BUILD_CLIPBOARD)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(GTK4 QUIET IMPORTED_TARGET gtk4)
  endif()
  if(TARGET PkgConfig::GTK4)
    add_executable(MowsieClipboard ObserverC++/Lens/Clipboard/Helper.cpp)
    target_compile_features(MowsieClipboard PRIVATE cxx_std_20)
    target_include_directories(MowsieClipboard PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(MowsieClipboard PRIVATE PkgConfig::GTK4)
    add_dependencies(Mowsie MowsieClipboard)
    install(TARGETS MowsieClipboard RUNTIME DESTINATION .)
  else()
    message(STATUS "GTK 4 development files unavailable. Using terminal and system clipboard fallbacks.")
  endif()
endif()
install(TARGETS Mowsie RUNTIME DESTINATION .)
install(PROGRAMS Mowsie.sh DESTINATION .)
install(FILES Relic/Invoke DESTINATION .)
