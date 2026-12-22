add_executable(DemoSeed Seed.cpp)
target_link_libraries(DemoSeed PRIVATE RelicIdentity)
set_target_properties(DemoSeed PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

add_executable(Optics Optics.cpp)
target_link_libraries(Optics PRIVATE RelicIdentity)

add_executable(Parallax Parallax.cpp)
target_link_libraries(Parallax PRIVATE RelicIdentity)

add_executable(Positions Positions.cpp)
target_link_libraries(Positions PRIVATE RelicIdentity)
