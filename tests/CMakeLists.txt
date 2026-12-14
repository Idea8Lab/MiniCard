add_executable(minicad_tests
  MathTest.cpp
  IntersectTest.cpp
  MeshTest.cpp
  SceneTest.cpp
  CommandTest.cpp
  CameraTest.cpp
  ToolTest.cpp
  SerializerTest.cpp
  ExportTest.cpp
  DxfTest.cpp
  EphemerisTest.cpp)

target_link_libraries(minicad_tests PRIVATE minicad::core minicad_solar_sim minicad_options GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(minicad_tests DISCOVERY_MODE PRE_TEST)
