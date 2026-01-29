cmake_minimum_required(VERSION 3.20)
project(TerrainEngine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------- MSVC 编译选项 ----------------
if (MSVC)
  add_compile_options(/W4 /permissive- /MP /EHsc)
  add_definitions(-D_CRT_SECURE_NO_WARNINGS)
endif()

# ---------------- 依赖（vcpkg manifest 或系统包） ----------------
find_package(OpenGL REQUIRED)       # OpenGL::GL
find_package(glfw3 CONFIG REQUIRED) # glfw
find_package(glad CONFIG REQUIRED)  # glad::glad
find_package(glm CONFIG REQUIRED)   # glm::glm
find_package(Threads REQUIRED)      # Threads::Threads

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

# ---------------- 源码清单 ----------------
set(SOURCES
  ${SRC_DIR}/main.cpp

  # legacy / old terrain (still referenced by some code)
  ${SRC_DIR}/iso_terrain_fast.cpp
  ${SRC_DIR}/iso_terrain_fast.h

  ${SRC_DIR}/heightmap_terrain.cpp
  ${SRC_DIR}/heightmap_terrain.h

  ${SRC_DIR}/stb_easy_font.h

  # render
  ${SRC_DIR}/render/shader_utils.cpp
  ${SRC_DIR}/render/shader_utils.h
  ${SRC_DIR}/render/gl_program.cpp
  ${SRC_DIR}/render/gl_program.h
  ${SRC_DIR}/render/mesh_gpu.cpp
  ${SRC_DIR}/render/mesh_gpu.h
  ${SRC_DIR}/render/terrain_renderer.cpp
  ${SRC_DIR}/render/terrain_renderer.h

  # ui
  ${SRC_DIR}/ui/hud.cpp
  ${SRC_DIR}/ui/hud.h

  # game
  ${SRC_DIR}/game/camera.cpp
  ${SRC_DIR}/game/camera.h
  ${SRC_DIR}/game/input_glfw.cpp
  ${SRC_DIR}/game/input_glfw.h
  ${SRC_DIR}/game/player.cpp
  ${SRC_DIR}/game/player.h

  # physics
  ${SRC_DIR}/physics/mesh_ccd.cpp
  ${SRC_DIR}/physics/mesh_ccd.h
  ${SRC_DIR}/physics/ball_experiment.cpp
  ${SRC_DIR}/physics/ball_experiment.h

  # terrain async
  ${SRC_DIR}/terrain/terrain_async.cpp
  ${SRC_DIR}/terrain/terrain_async.h

  # terrain - field
  ${SRC_DIR}/terrain/field/multilayer_field.cpp
  ${SRC_DIR}/terrain/field/multilayer_field.h
  ${SRC_DIR}/terrain/field/tunnel_field.cpp
  ${SRC_DIR}/terrain/field/tunnel_field.h
  ${SRC_DIR}/terrain/field/density_field.h
  ${SRC_DIR}/terrain/field/field_common.h

  # terrain - grid
  ${SRC_DIR}/terrain/grid/scalar_grid3d.cpp
  ${SRC_DIR}/terrain/grid/scalar_grid3d.h
  ${SRC_DIR}/terrain/grid/grid_sampler.cpp
  ${SRC_DIR}/terrain/grid/grid_sampler.h
  ${SRC_DIR}/terrain/grid/grid_io.cpp
  ${SRC_DIR}/terrain/grid/grid_io.h
  ${SRC_DIR}/terrain/grid/grid_log.cpp
  ${SRC_DIR}/terrain/grid/grid_log.h
  ${SRC_DIR}/terrain/grid/grid_spec.h   # ✅ 只有 .h，没有 .cpp，别写错

  # terrain - meshing
  ${SRC_DIR}/terrain/meshing/surface_nets_mesher.cpp
  ${SRC_DIR}/terrain/meshing/surface_nets_mesher.h
  ${SRC_DIR}/terrain/meshing/meshing_log.cpp
  ${SRC_DIR}/terrain/meshing/meshing_log.h
  ${SRC_DIR}/terrain/meshing/iso_mesh.h
)

add_executable(terrain ${SOURCES})

target_include_directories(terrain PRIVATE
  ${SRC_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/external
)

target_link_libraries(terrain PRIVATE
  glfw
  glad::glad
  glm::glm
  OpenGL::GL
  Threads::Threads
)

if (MSVC)
  set_property(TARGET terrain PROPERTY
    VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SOURCES})
