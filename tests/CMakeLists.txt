add_executable(draft3d_tests
  MathTest.cpp
  IntersectTest.cpp
  MeshTest.cpp
  SceneTest.cpp
  CommandTest.cpp
  CameraTest.cpp
  ToolTest.cpp
  SerializerTest.cpp
  ExportTest.cpp)

target_link_libraries(draft3d_tests PRIVATE draft3d::core draft3d_options GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(draft3d_tests DISCOVERY_MODE PRE_TEST)
