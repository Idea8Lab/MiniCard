add_executable(draft3d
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

target_include_directories(draft3d PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(draft3d PRIVATE GLFW_INCLUDE_NONE)
target_link_libraries(draft3d PRIVATE draft3d::core draft3d_options imgui glfw)
