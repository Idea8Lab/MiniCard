add_library(minicad_solar_sim STATIC Ephemeris.cpp)
target_include_directories(minicad_solar_sim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(minicad_solar_sim PUBLIC minicad::core PRIVATE minicad_options)

if(NOT (MINICAD_BUILD_APP AND MINICAD_BUILD_SOLAR_DEMO))
  return()
endif()

set(MINICAD_SOLAR_TEXTURE_DIR "${CMAKE_CURRENT_BINARY_DIR}/textures")
set(MINICAD_SOLAR_TEXTURE_URL "https://www.solarsystemscope.com/textures/download")
set(MINICAD_SOLAR_TEXTURES
  2k_sun.jpg ff0f076ba65e03b5ab518451bc96699325be38e3ccbdd5869ee1c00f3a0c8816
  2k_mercury.jpg 5a5c80607f643496bac9a631e71957def35ed788895f18b678ac849c2b38e48a
  2k_venus_atmosphere.jpg 225012ad4911730605c4e189ca2a3bf674fce50cc48aab4102b936b47d6991ac
  2k_earth_daymap.jpg 767ee1dc6eb3802699bfccf6f264880f8acd0b80de3191cd24984fe279b07b7c
  2k_earth_nightmap.jpg c16fd1bc096ab91a5c5265c6ff9847c43f489f2e2ee790ccdbcbd03251cf3a5a
  2k_earth_clouds.jpg fffd7f68d41b37274822150e54a6ef605af1d3ec35624d9f628c3b896bfa42ed
  2k_mars.jpg 2d187f3e77a98eaa8cea5f4cc722f633c122ef170b9e94ace6b5fb6cbc3f8e01
  2k_jupiter.jpg b0f04d005350252636b0e3396fc592548cbd9e9126b269d32d5c6abd4b0e4f2b
  2k_saturn.jpg 54a900ca9bf7ab62e70f862852759abdf342e6d6436a95a2fe9ebdb6bcd3bbac
  2k_saturn_ring_alpha.png 4b0644b2f3ef259fd0bfaedd9dc52f9e7d9738f65f50363e8c4dd19f650d7334
  2k_uranus.jpg d15239d46f82d3ea13d2b260b5b29b2a382f42f2916dae0694d0387b1204a09d
  2k_neptune.jpg cb42ea82709741d28b0af44d8b283cbc6dbd0c521a7f0e1e1e010ade00977df6
  2k_stars_milky_way.jpg ec2240e6f3784d962ab81609b228bfd470e87c86d1fed5e99134d4cd3de24239)

if(MINICAD_SOLAR_DOWNLOAD_TEXTURES)
  list(LENGTH MINICAD_SOLAR_TEXTURES entry_count)
  math(EXPR last_index "${entry_count} - 1")
  foreach(index RANGE 0 ${last_index} 2)
    math(EXPR hash_index "${index} + 1")
    list(GET MINICAD_SOLAR_TEXTURES ${index} file_name)
    list(GET MINICAD_SOLAR_TEXTURES ${hash_index} expected_hash)
    set(destination "${MINICAD_SOLAR_TEXTURE_DIR}/${file_name}")

    if(EXISTS "${destination}")
      file(SHA256 "${destination}" actual_hash)
      if(actual_hash STREQUAL expected_hash)
        continue()
      endif()
    endif()

    message(STATUS "Downloading ${file_name} (Solar System Scope, CC BY 4.0)")
    file(DOWNLOAD "${MINICAD_SOLAR_TEXTURE_URL}/${file_name}" "${destination}" STATUS download_status TLS_VERIFY ON)
    list(GET download_status 0 download_code)
    if(download_code EQUAL 0)
      file(SHA256 "${destination}" actual_hash)
    endif()
    if(NOT download_code EQUAL 0 OR NOT actual_hash STREQUAL expected_hash)
      file(REMOVE "${destination}")
      message(WARNING "Could not fetch ${file_name}; minicad_solar will draw that body in a flat colour")
    endif()
  endforeach()
endif()

add_executable(minicad_solar
  main.cpp
  SolarApp.cpp
  SolarRenderer.cpp
  Texture.cpp)

target_include_directories(minicad_solar SYSTEM PRIVATE ${stb_SOURCE_DIR})
target_compile_definitions(minicad_solar PRIVATE MINICAD_SOLAR_TEXTURE_DIR="${MINICAD_SOLAR_TEXTURE_DIR}")
target_link_libraries(minicad_solar PRIVATE minicad_solar_sim minicad_app_common minicad_options)
