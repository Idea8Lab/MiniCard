add_library(minicad_options INTERFACE)

if(MSVC)
  target_compile_options(minicad_options INTERFACE /W4 /permissive- /utf-8 /Zc:preprocessor)
  target_compile_definitions(minicad_options INTERFACE NOMINMAX _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
  if(MINICAD_WARNINGS_AS_ERRORS)
    target_compile_options(minicad_options INTERFACE /WX)
  endif()
else()
  target_compile_options(minicad_options INTERFACE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wnon-virtual-dtor
    -Wold-style-cast
    -Wcast-align
    -Woverloaded-virtual
    -Wimplicit-fallthrough)
  if(MINICAD_WARNINGS_AS_ERRORS)
    target_compile_options(minicad_options INTERFACE -Werror)
  endif()
endif()

if(MINICAD_SANITIZE)
  if(MSVC)
    message(WARNING "MINICAD_SANITIZE is only supported with GCC and Clang")
  else()
    target_compile_options(minicad_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_link_options(minicad_options INTERFACE -fsanitize=address,undefined)
  endif()
endif()
