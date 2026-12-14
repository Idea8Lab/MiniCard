add_library(minicad_core STATIC
  src/math/Mat4.cpp
  src/math/Quat.cpp
  src/math/Intersect.cpp
  src/geometry/Mesh.cpp
  src/geometry/Primitives.cpp
  src/scene/Shape.cpp
  src/scene/Entity.cpp
  src/scene/Scene.cpp
  src/scene/Selection.cpp
  src/edit/Commands.cpp
  src/edit/CommandStack.cpp
  src/edit/WorkPlane.cpp
  src/view/OrbitCamera.cpp
  src/tools/Tool.cpp
  src/tools/SelectTool.cpp
  src/tools/PrimitiveTool.cpp
  src/tools/PolylineTool.cpp
  src/io/SceneSerializer.cpp
  src/io/MeshExport.cpp
  src/io/AciColors.cpp
  src/io/Dxf.cpp)

add_library(minicad::core ALIAS minicad_core)

target_include_directories(minicad_core PUBLIC include)
target_compile_features(minicad_core PUBLIC cxx_std_20)
target_link_libraries(minicad_core PRIVATE minicad_options)
