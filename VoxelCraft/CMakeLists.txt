cmake_minimum_required(VERSION 3.20)
project(VoxelCraft VERSION 0.3.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(voxelcraft_core STATIC
  src/block.cpp
  src/chunk.cpp
  src/world.cpp
  src/greedy_mesher.cpp
  src/chunk_mesher.cpp
  src/player.cpp
  src/world_store.cpp
  src/terrain_generator.cpp
  src/chunk_streamer.cpp
  src/chunk_store.cpp
  src/texture_atlas.cpp
)
target_include_directories(voxelcraft_core PUBLIC include)
target_compile_features(voxelcraft_core PUBLIC cxx_std_17)

if(MSVC)
  target_compile_options(voxelcraft_core PRIVATE /W4 /permissive- /EHsc)
else()
  target_compile_options(voxelcraft_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
  add_executable(VoxelCraft WIN32
    src/platform/win32_main.cpp
    src/png_loader_win32.cpp
  )
  target_link_libraries(VoxelCraft PRIVATE
    voxelcraft_core opengl32 gdi32 user32 psapi windowscodecs ole32
  )
  if(MSVC)
    target_compile_options(VoxelCraft PRIVATE /W4 /permissive- /EHsc)
  endif()
  install(TARGETS VoxelCraft RUNTIME DESTINATION .)
else()
  add_executable(voxelcraft_headless src/app/headless_main.cpp)
  target_link_libraries(voxelcraft_headless PRIVATE voxelcraft_core)
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(voxelcraft_tests tests/test_main.cpp)
  target_link_libraries(voxelcraft_tests PRIVATE voxelcraft_core)
  add_test(NAME voxelcraft_core_tests COMMAND voxelcraft_tests)
endif()
