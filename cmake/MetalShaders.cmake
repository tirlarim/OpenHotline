# Compiles every .metal file of a directory and links them into one library.
# New files are picked up without a change here. The compiler writes a dependency file for each shader,
# so editing a header rebuilds only the shaders that include it.
function(add_metal_shader_library shader_dir output_library)
  find_program(XCRUN_EXECUTABLE xcrun REQUIRED)
  set(compiled_dir "${CMAKE_CURRENT_BINARY_DIR}/compiled_shaders")
  file(MAKE_DIRECTORY "${compiled_dir}")
  if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(metal_sdk iphoneos)
    set(metal_minimum "-mios-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
  else()
    set(metal_sdk macosx)
    set(metal_minimum "-mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
  endif()
  file(GLOB shaders CONFIGURE_DEPENDS "${shader_dir}/*.metal")
  if(NOT shaders)
    message(FATAL_ERROR "No .metal files in ${shader_dir}")
  endif()

  set(objects)
  foreach(shader IN LISTS shaders)
    cmake_path(GET shader STEM name)
    set(object "${compiled_dir}/${name}.air")
    add_custom_command(
      OUTPUT "${object}"
      COMMAND "${XCRUN_EXECUTABLE}" --sdk ${metal_sdk} metal -std=metal4.0 -Wall -Wextra -Werror
        "${metal_minimum}"
        -I "${shader_dir}" -MMD -MF "${object}.d" -MT "${object}"
        -c "${shader}" -o "${object}"
      DEPENDS "${shader}"
      DEPFILE "${object}.d"
      COMMENT "Compile ${name}.metal"
      VERBATIM
    )
    list(APPEND objects "${object}")
  endforeach()

  add_custom_command(
    OUTPUT "${output_library}"
    COMMAND "${XCRUN_EXECUTABLE}" --sdk ${metal_sdk} metallib ${objects} -o "${output_library}"
    DEPENDS ${objects}
    COMMENT "Link the Metal shader library"
    VERBATIM
  )
endfunction()
