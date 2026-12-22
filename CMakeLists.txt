cmake_minimum_required(VERSION 3.20)
project(Mowsie VERSION 0.4.0 LANGUAGES CXX)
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
  Relic/Inlay/Covet/Covet.cpp Relic/Inlay/Invoke/Invoke.cpp Relic/Inlay/Attune/Attune.cpp)
target_compile_features(RelicIdentity PUBLIC cxx_std_20)
target_include_directories(RelicIdentity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(RelicIdentity PUBLIC Core)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(RelicIdentity PRIVATE -Wall -Wextra -Wconversion -Wshadow)
endif()

# Single production executable.
add_executable(Mowsie
  Observer/Interface/Interface.cpp
  Observer/Session/Session.cpp
  Observer/Crumb/Crumb.cpp
  Observer/Lens/Clipboard/Clipboard.cpp
  Observer/Prism/Prism.cpp
  Observer/Relic/Relic.cpp
  Observer/Core/Core.cpp
  Observer/Lens/Render.cpp
  Observer/Lens/Navigation.cpp
  Observer/Lens/Input.cpp
  Observer/Lens/Formatting.cpp
  Observer/Shard/Shard.cpp)
target_include_directories(Mowsie PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Mowsie PRIVATE RelicIdentity)
target_compile_definitions(Mowsie PRIVATE MOWSIE_VERSION="${PROJECT_VERSION}")
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(Mowsie PRIVATE -Wall -Wextra -Wconversion -Wshadow)
endif()

option(MOWSIE_BUILD_DEMO "Build DemoSeed" ON)
if(MOWSIE_BUILD_DEMO)
  enable_testing()
  add_subdirectory(Demo)
  add_test(NAME PrismLifecycle COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/Demo/Verify.sh" "$<TARGET_FILE:DemoSeed>")
  add_test(NAME Optics COMMAND Optics)
  add_test(NAME Parallax COMMAND Parallax)
  add_test(NAME Positions COMMAND Positions)
endif()

# Keep headless builds independent of desktop libraries.
option(MOWSIE_BUILD_CLIPBOARD "Build the optional GTK 4 desktop clipboard companion" ON)
if(MOWSIE_BUILD_CLIPBOARD)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(GTK4 QUIET IMPORTED_TARGET gtk4)
  endif()
  if(TARGET PkgConfig::GTK4)
    add_executable(MowsieClipboard Observer/Lens/Clipboard/Helper.cpp)
    target_link_libraries(MowsieClipboard PRIVATE PkgConfig::GTK4)
    add_dependencies(Mowsie MowsieClipboard)
    install(TARGETS MowsieClipboard RUNTIME DESTINATION .)
  else()
    message(STATUS "GTK 4 development files unavailable. Using terminal and system clipboard fallbacks.")
  endif()
endif()
install(TARGETS Mowsie RUNTIME DESTINATION .)
install(PROGRAMS Mowsie.sh DESTINATION .)
install(FILES Invoke DESTINATION .)
