add_library(draft3d_options INTERFACE)

if(MSVC)
  target_compile_options(draft3d_options INTERFACE /W4 /permissive- /utf-8 /Zc:preprocessor)
  target_compile_definitions(draft3d_options INTERFACE NOMINMAX _USE_MATH_DEFINES)
  if(DRAFT3D_WARNINGS_AS_ERRORS)
    target_compile_options(draft3d_options INTERFACE /WX)
  endif()
else()
  target_compile_options(draft3d_options INTERFACE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wnon-virtual-dtor
    -Wold-style-cast
    -Wcast-align
    -Woverloaded-virtual
    -Wimplicit-fallthrough)
  if(DRAFT3D_WARNINGS_AS_ERRORS)
    target_compile_options(draft3d_options INTERFACE -Werror)
  endif()
endif()

if(DRAFT3D_SANITIZE)
  if(MSVC)
    message(WARNING "DRAFT3D_SANITIZE is only supported with GCC and Clang")
  else()
    target_compile_options(draft3d_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_link_options(draft3d_options INTERFACE -fsanitize=address,undefined)
  endif()
endif()
