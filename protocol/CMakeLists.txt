find_program(FLATC_BIN flatc REQUIRED)

file(GLOB FBS_FILES "*.fbs")
file(GLOB HEADER_FILES "*.h")

set(CPP_DIR "${CMAKE_CURRENT_BINARY_DIR}/cpp")
file(MAKE_DIRECTORY "${CPP_DIR}")

set(CPP_HEADERS "")

foreach(FBS_FILE IN LISTS FBS_FILES)
    get_filename_component(FBS_NAME "${FBS_FILE}" NAME_WE)

    set(CPP_HEADER "${CPP_DIR}/${FBS_NAME}_generated.h")
    add_custom_command(
        OUTPUT "${CPP_HEADER}"
        COMMAND "${FLATC_BIN}"
                --cpp
                -I "${CMAKE_CURRENT_SOURCE_DIR}"
                -o "${CPP_DIR}"
                "${FBS_FILE}"
        DEPENDS ${FBS_FILES}
        COMMENT "Generating C++ FlatBuffers header: ${FBS_NAME}.fbs"
        VERBATIM
    )
    list(APPEND CPP_HEADERS "${CPP_HEADER}")
endforeach()

foreach(HEADER_FILE IN LISTS HEADER_FILES)
    get_filename_component(HEADER_NAME "${HEADER_FILE}" NAME)

    set(DEST_HEADER "${CPP_DIR}/${HEADER_NAME}")
    add_custom_command(
        OUTPUT "${DEST_HEADER}"
        DEPENDS "${HEADER_FILE}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${HEADER_FILE}" "${DEST_HEADER}"
        COMMENT "Copying included protocol header: ${HEADER_NAME}"
    )
    list(APPEND CPP_HEADERS "${DEST_HEADER}")
endforeach()

set(PROTOCOL_INCLUDE_DIR ${CPP_DIR} PARENT_SCOPE)
set(PROTOCOL_HEADERS ${CPP_HEADERS} PARENT_SCOPE)
add_custom_target(protocol_gen DEPENDS ${CPP_HEADERS})
