add_library(minicad_app_common STATIC
  gl/Gl.cpp
  render/Shader.cpp
  render/Screenshot.cpp
  render/Texture.cpp
  ui/Demo.cpp)

target_include_directories(minicad_app_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(minicad_app_common SYSTEM PRIVATE ${stb_SOURCE_DIR})
target_compile_definitions(minicad_app_common PUBLIC GLFW_INCLUDE_NONE)
target_link_libraries(minicad_app_common PUBLIC minicad::core imgui glfw PRIVATE minicad_options)

add_executable(minicad
  main.cpp
  render/GpuBuffers.cpp
  render/Renderer.cpp
  ui/Application.cpp
  ui/Panels.cpp
  ui/SampleScene.cpp)

target_compile_definitions(minicad PRIVATE
  MINICAD_TEXTURE_DIR="${CMAKE_BINARY_DIR}/demos/solar_system/textures")
target_link_libraries(minicad PRIVATE minicad_app_common minicad_options)
