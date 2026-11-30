# SPDX-License-Identifier: GPL-3.0-or-later
# Full builds consume a source-matched shader header or regenerate it.
set(RETROGIVA_SHADER_HEADER "" CACHE FILEPATH "Pre-generated shader header from the matching CI run")
set(_shader_dir "${PROJECT_SOURCE_DIR}/src/backends/graphics/sdl3/shaders")
set(_shader_out "${PROJECT_BINARY_DIR}/generated/retrogiva_generated_shaders.h")
if(RETROGIVA_SHADER_HEADER)
  if(NOT EXISTS "${RETROGIVA_SHADER_HEADER}")
    message(FATAL_ERROR "RETROGIVA_SHADER_HEADER not found: ${RETROGIVA_SHADER_HEADER}")
  endif()
  file(READ "${RETROGIVA_SHADER_HEADER}" _shader_text)
  foreach(stage vert frag)
    file(SHA256 "${_shader_dir}/draw.${stage}" _hash)
    string(FIND "${_shader_text}" "// sha256 draw.${stage} ${_hash}" _match)
    if(_match EQUAL -1)
      message(FATAL_ERROR "Pre-generated shader header does not match draw.${stage}; regenerate or download the matching CI artifact")
    endif()
  endforeach()
  file(SHA256 "${_shader_dir}/draw.vert" _skin_hash)
  string(FIND "${_shader_text}" "// sha256 draw.vert skinned ${_skin_hash}" _skin_match)
  if(_skin_match EQUAL -1)
    message(FATAL_ERROR "Pre-generated header lacks matching skinned vertex shader")
  endif()
  unset(_shader_text)
  configure_file("${RETROGIVA_SHADER_HEADER}" "${_shader_out}" COPYONLY)
else()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  find_program(RETROGIVA_GLSLANG glslangValidator REQUIRED)
  find_program(RETROGIVA_SPIRV_CROSS spirv-cross REQUIRED)
  find_program(RETROGIVA_SPIRV_VAL spirv-val REQUIRED)
  add_custom_command(OUTPUT "${_shader_out}"
    COMMAND "${Python3_EXECUTABLE}" "${_shader_dir}/generate.py"
      --source "${_shader_dir}" --output "${_shader_out}"
      --glslang "${RETROGIVA_GLSLANG}" --cross "${RETROGIVA_SPIRV_CROSS}"
      --validator "${RETROGIVA_SPIRV_VAL}"
    DEPENDS "${_shader_dir}/generate.py" "${_shader_dir}/draw.vert" "${_shader_dir}/draw.frag"
    VERBATIM COMMENT "Compiling and validating Retrogiva Vulkan and Metal shaders")
endif()
add_custom_target(retrogiva_shaders DEPENDS "${_shader_out}")
add_dependencies(retrogiva_backend_sdl3 retrogiva_shaders)
target_include_directories(retrogiva_backend_sdl3 PRIVATE "${PROJECT_BINARY_DIR}/generated")
