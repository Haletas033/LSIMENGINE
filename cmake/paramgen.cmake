set(SHADER_SOURCE_DIR "${CMAKE_SOURCE_DIR}/shaders")
set(PARAM_OUTPUT_DIR "${CMAKE_BINARY_DIR}/params")

file(GLOB_RECURSE SHADER_SOURCES
        "${SHADER_SOURCE_DIR}/*.vert"
        "${SHADER_SOURCE_DIR}/*.frag"
        "${SHADER_SOURCE_DIR}/*.geom"
        "${SHADER_SOURCE_DIR}/*.comp"
)

set(PARAM_OUTPUT_FILES "")

foreach (SHADER_SRC ${SHADER_SOURCES})
    get_filename_component(SHADER_NAME ${SHADER_SRC} NAME)
    set(PARAMS_OUT "${PARAM_OUTPUT_DIR}/${SHADER_NAME}.params")

    add_custom_command(
            OUTPUT "${PARAMS_OUT}"
            COMMAND paramgen "${SHADER_SRC}" "${PARAMS_OUT}"
            DEPENDS "${SHADER_SRC}" paramgen
            COMMENT "Generating params: ${SHADER_NAME} -> ${SHADER_NAME}.params"
            VERBATIM
    )

    list(APPEND PARAM_OUTPUT_FILES "${PARAMS_OUT}")
endforeach()

add_custom_target(generate_params DEPENDS ${PARAM_OUTPUT_FILES})
add_dependencies(generate_params paramgen)