cmake_minimum_required(VERSION 3.20)
project(TerrainEngineStep2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 让 MSVC 更严格一点
if (MSVC)
  add_compile_options(/W4 /permissive-)
endif()

# vcpkg manifest 会让 VS 自动找到这些包
find_package(glfw3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

add_executable(terrain_step2
  src/main.cpp
  src/voxel_terrain.cpp
  external/stb_easy_font.h
  src/stb_easy_font.h
  "src/iso_terrain_fast.h" "src/iso_terrain_fast.cpp")

target_sources(terrain_step2
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/voxel_terrain.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/stb_easy_font.h
)

# Windows 下 OpenGL 库名为 opengl32
if (WIN32)
  target_link_libraries(terrain_step2 PRIVATE
    glfw
    glad::glad
    glm::glm
    opengl32
  )
else()
  target_link_libraries(terrain_step2 PRIVATE
    glfw
    glad::glad
    glm::glm
  )
endif()

# 头文件目录（若需要）
target_include_directories(terrain_step2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)