# Copyright 2025-2026 ExoSpaceLabs
# SPDX-License-Identifier: Apache-2.0

set(ENCODER_EXEC "ccsds_encoder")

message(STATUS "Building: ${ENCODER_EXEC}")

# Collect all source files for the encoder executable
set(ENCODER_SOURCES
    "${SOURCE_DIR}/exec_encoder.cpp"
    "${SOURCE_DIR}/exec_utils.cpp"
)
set(DECODER_HEADERS
    "${INCLUDE_DIR}/exec_utils.h"
)
# Create the encoder executable target
add_executable(${ENCODER_EXEC} ${ENCODER_SOURCES} ${DECODER_HEADERS})

# Add include directories to the encoder target
target_include_directories(${ENCODER_EXEC} PRIVATE ${INCLUDE_DIR})

# Link the encoder executable with the library
target_link_libraries(${ENCODER_EXEC} PRIVATE ${LIB_NAME})

# Set the output directory for the encoder executable
set_target_properties(${ENCODER_EXEC} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${BINARY_OUTPUT_DIR}          # Specifies where the executable is placed
)

ccsdspack_set_tool_install_rpath(${ENCODER_EXEC})

install(TARGETS ${ENCODER_EXEC}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}   # .dll / executables on Windows
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
