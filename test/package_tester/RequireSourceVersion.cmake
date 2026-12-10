# Copyright 2025-2026 ExoSpaceLabs
# SPDX-License-Identifier: Apache-2.0

# External qualification consumers must test the exact checkout version.
# Resolve the path relative to this module, independently of the build directory.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../../VERSION"
    CCSDSPACK_EXPECTED_VERSION LIMIT_COUNT 1)
string(STRIP "${CCSDSPACK_EXPECTED_VERSION}" CCSDSPACK_EXPECTED_VERSION)
if(NOT CCSDSPACK_EXPECTED_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "Invalid source VERSION: '${CCSDSPACK_EXPECTED_VERSION}'")
endif()

find_package(CCSDSPack ${CCSDSPACK_EXPECTED_VERSION} EXACT CONFIG REQUIRED)
message(STATUS "Qualified CCSDSPack package version: ${CCSDSPack_VERSION}")
