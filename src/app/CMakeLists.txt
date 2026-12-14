add_executable(minicad
  main.cpp
  gl/Gl.cpp
  render/Shader.cpp
  render/GpuBuffers.cpp
  render/Renderer.cpp
  render/Screenshot.cpp
  ui/Application.cpp
  ui/Demo.cpp
  ui/Panels.cpp
  ui/SampleScene.cpp)

target_include_directories(minicad PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(minicad PRIVATE GLFW_INCLUDE_NONE)
target_link_libraries(minicad PRIVATE minicad::core minicad_options imgui glfw)
