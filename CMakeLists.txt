cmake_minimum_required(VERSION 3.21)
project(SpaceTrucking LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  add_compile_options(/W4 /permissive-)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(Threads REQUIRED)
add_library(flight src/flight.cpp src/prepare.cpp src/simulation.cpp)
target_include_directories(flight PUBLIC src)
target_link_libraries(flight PUBLIC Threads::Threads)

enable_testing()
add_executable(flight_tests tests/flight.cpp)
target_link_libraries(flight_tests PRIVATE flight)
add_test(NAME flight COMMAND flight_tests)

option(BUILD_PLAYGROUND "Build the SDL flight playground" ON)
if(BUILD_PLAYGROUND)
  find_package(SDL3 3.4 REQUIRED CONFIG)
  find_program(GLSLANG NAMES glslangValidator glslang REQUIRED)
  set(spv "${CMAKE_CURRENT_BINARY_DIR}/planet.spv")
  add_custom_command(OUTPUT "${spv}"
    COMMAND "${GLSLANG}" -V "${CMAKE_CURRENT_SOURCE_DIR}/shaders/planet.frag" -o "${spv}"
    DEPENDS shaders/planet.frag VERBATIM)
  set(shader "${spv}")
  if(APPLE)
    find_program(SPIRV_CROSS spirv-cross REQUIRED)
    set(shader "${CMAKE_CURRENT_BINARY_DIR}/planet.metal")
    add_custom_command(OUTPUT "${shader}"
      COMMAND "${SPIRV_CROSS}" "${spv}" --msl --output "${shader}"
      DEPENDS "${spv}" VERBATIM)
  endif()
  add_custom_target(planet DEPENDS "${shader}")
  add_executable(playground src/main.cpp src/render.cpp src/hud.cpp)
  add_dependencies(playground planet)
  target_compile_definitions(playground PRIVATE PLANET_SHADER="${shader}")
  target_link_libraries(playground PRIVATE flight SDL3::SDL3)
  if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET playground POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:playground>")
  endif()
endif()
