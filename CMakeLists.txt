# Copyright 2025-2026 ExoSpaceLabs
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.16)

set(LIB_NAME "CCSDSPack")
set(C_CORE_NAME "CCSDSPackC")
# VERSION is the single source of truth for project/package/release versions.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" CCSDSPACK_VERSION LIMIT_COUNT 1)
string(STRIP "${CCSDSPACK_VERSION}" CCSDSPACK_VERSION)
if(NOT CCSDSPACK_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "Invalid VERSION '${CCSDSPACK_VERSION}'; expected MAJOR.MINOR.PATCH")
endif()
string(REPLACE "." ";" CCSDSPACK_VERSION_PARTS "${CCSDSPACK_VERSION}")
list(GET CCSDSPACK_VERSION_PARTS 0 MAJOR)
list(GET CCSDSPACK_VERSION_PARTS 1 MINOR)
list(GET CCSDSPACK_VERSION_PARTS 2 PATCH)
set(VER "-v${MAJOR}.${MINOR}.${PATCH}")
set(LIB_VERSIONED "${LIB_NAME}${VER}")

# C is the protocol-core language. C++ is enabled only when the compatibility
# and convenience layer is requested so the C core can be configured and built
# with no C++ compiler available.
project(${LIB_NAME} VERSION ${MAJOR}.${MINOR}.${PATCH} LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(CCSDSPACK_BUILD_CPP "Build the established C++17 CCSDSPack API above the C11 core." ON)
if(CCSDSPACK_BUILD_CPP)
    enable_language(CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

option(CCSDSPACK_BUILD_MCU "Build the CCSDSPack static library for MCU/bare-metal consumers." OFF)
set(CCSDSPACK_MCU_FLAGS "" CACHE STRING "Extra MCU-specific compiler flags (e.g. -fno-exceptions -fno-rtti)")

if(CCSDSPACK_BUILD_MCU)
    set(_CCSDSPACK_C_TESTS_DEFAULT OFF)
else()
    set(_CCSDSPACK_C_TESTS_DEFAULT ON)
endif()
option(CCSDSPACK_BUILD_C_TESTS "Build the C11 core regression executable." ${_CCSDSPACK_C_TESTS_DEFAULT})

message(STATUS "Flags:")
message(STATUS "  -DCCSDSPACK_BUILD_CPP=${CCSDSPACK_BUILD_CPP}")
message(STATUS "  -DCCSDSPACK_BUILD_MCU=${CCSDSPACK_BUILD_MCU}")
message(STATUS "  -DCCSDSPACK_BUILD_C_TESTS=${CCSDSPACK_BUILD_C_TESTS}")
if(CCSDSPACK_MCU_FLAGS)
    message(STATUS "  -DCCSDSPACK_MCU_FLAGS=${CCSDSPACK_MCU_FLAGS}")
endif()

set(SOURCE_DIR "${CMAKE_SOURCE_DIR}/src")
set(INCLUDE_DIR "${CMAKE_SOURCE_DIR}/inc")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

include(GNUInstallDirs)

# Installed binaries must never search a source or build directory. CMake
# computes build-tree RPATH from linked targets; the install tree is relocatable.
if(UNIX AND NOT CCSDSPACK_BUILD_MCU)
    if(APPLE)
        set(CCSDSPACK_LOADER_ORIGIN "@loader_path")
    else()
        set(CCSDSPACK_LOADER_ORIGIN "$ORIGIN")
    endif()
    file(RELATIVE_PATH CCSDSPACK_BIN_TO_LIB
        "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")
endif()

function(ccsdspack_set_tool_install_rpath target)
    if(UNIX AND NOT CCSDSPACK_BUILD_MCU)
        set_target_properties(${target} PROPERTIES
            INSTALL_RPATH "${CCSDSPACK_LOADER_ORIGIN}/${CCSDSPACK_BIN_TO_LIB}"
            INSTALL_RPATH_USE_LINK_PATH FALSE)
    endif()
endfunction()

if(WIN32)
    set(LIBRARY_OUTPUT_DIR "${CMAKE_BINARY_DIR}/lib")
    set(BINARY_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin")
else()
    set(LIBRARY_OUTPUT_DIR "${CMAKE_SOURCE_DIR}/lib")
    set(BINARY_OUTPUT_DIR "${CMAKE_SOURCE_DIR}/bin")
endif()

set(C_CORE_SOURCES
    "${SOURCE_DIR}/c/error.c"
    "${SOURCE_DIR}/c/crc.c"
    "${SOURCE_DIR}/c/cuc.c"
    "${SOURCE_DIR}/c/packet_encode.c"
    "${SOURCE_DIR}/c/packet_view.c"
    "${SOURCE_DIR}/c/primary_header.c"
    "${SOURCE_DIR}/c/pus_tc.c"
    "${SOURCE_DIR}/c/validation.c"
    "${SOURCE_DIR}/c/pus_tm.c"
    "${SOURCE_DIR}/c/reassembly.c"
    "${SOURCE_DIR}/c/segmentation.c"
    "${SOURCE_DIR}/c/stream.c"
    "${SOURCE_DIR}/c/stream_receiver.c"
)

if(CCSDSPACK_BUILD_MCU)
    add_library(${C_CORE_NAME} STATIC ${C_CORE_SOURCES})
else()
    add_library(${C_CORE_NAME} SHARED ${C_CORE_SOURCES})
endif()
add_library(ccsdspack::c ALIAS ${C_CORE_NAME})

target_include_directories(${C_CORE_NAME}
    PUBLIC
        $<BUILD_INTERFACE:${INCLUDE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features(${C_CORE_NAME} PUBLIC c_std_11)
set_target_properties(${C_CORE_NAME} PROPERTIES
    EXPORT_NAME c
    OUTPUT_NAME ccsdspack_c
)

if(CCSDSPACK_BUILD_MCU)
    target_compile_options(${C_CORE_NAME} PRIVATE
        -Os
        -ffunction-sections
        -fdata-sections
    )
    target_compile_definitions(${C_CORE_NAME} PUBLIC CCSDS_MCU)
    set_target_properties(${C_CORE_NAME} PROPERTIES
        POSITION_INDEPENDENT_CODE OFF
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    )
else()
    set_target_properties(${C_CORE_NAME} PROPERTIES
        VERSION ${MAJOR}.${MINOR}.${PATCH}
        SOVERSION ${MAJOR}
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
endif()

if(WIN32)
    set_target_properties(${C_CORE_NAME} PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

if(CCSDSPACK_BUILD_CPP)
    set(LIBRARY_SOURCES
        "${SOURCE_DIR}/CCSDSDataField.cpp"
        "${SOURCE_DIR}/CCSDSHeader.cpp"
        "${SOURCE_DIR}/CCSDSManager.cpp"
        "${SOURCE_DIR}/CCSDSTime.cpp"
        "${SOURCE_DIR}/CCSDSPacket.cpp"
        "${SOURCE_DIR}/CCSDSUtils.cpp"
        "${SOURCE_DIR}/CCSDSValidator.cpp"
        "${SOURCE_DIR}/PusSecondaryHeaderFactory.cpp"
        "${SOURCE_DIR}/PusSecondaryHeaders.cpp"
        "${SOURCE_DIR}/PusTailoring.cpp"
    )

    if(NOT CCSDSPACK_BUILD_MCU)
        list(APPEND LIBRARY_SOURCES "${SOURCE_DIR}/CCSDSConfig.cpp")
    endif()

    if(CCSDSPACK_BUILD_MCU)
        # Keep the established MCU C++ archive self-contained. The same C sources
        # also build the standalone pure-C archive above, so implementations remain
        # single-source while existing STM32 link lines continue to use libccsdspack.a.
        add_library(${LIB_NAME} STATIC ${LIBRARY_SOURCES} ${C_CORE_SOURCES})
        add_library(ccsdspack::mcu ALIAS ${LIB_NAME})
    else()
        add_library(${LIB_NAME} SHARED ${LIBRARY_SOURCES})
        add_library(ccsdspack::core ALIAS ${LIB_NAME})
        target_link_libraries(${LIB_NAME} PUBLIC ${C_CORE_NAME})
        if(UNIX)
            # The C++ shared library loads the installed C11 core beside it.
            set_target_properties(${LIB_NAME} PROPERTIES
                INSTALL_RPATH "${CCSDSPACK_LOADER_ORIGIN}"
                INSTALL_RPATH_USE_LINK_PATH FALSE)
        endif()
    endif()

    target_include_directories(${LIB_NAME}
        PUBLIC
            $<BUILD_INTERFACE:${INCLUDE_DIR}>
            $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    target_compile_features(${LIB_NAME} PUBLIC cxx_std_17)

    if(CCSDSPACK_BUILD_MCU)
        set(CCSDSPACK_MCU_COMPILE_FLAGS "")
        if(CCSDSPACK_MCU_FLAGS)
            separate_arguments(
                CCSDSPACK_MCU_COMPILE_FLAGS
                UNIX_COMMAND
                "${CCSDSPACK_MCU_FLAGS}"
            )
        endif()

        target_compile_options(${LIB_NAME} PRIVATE
            -Os
            -ffunction-sections
            -fdata-sections
            ${CCSDSPACK_MCU_COMPILE_FLAGS}
        )
        target_link_options(${LIB_NAME} PRIVATE -Wl,--gc-sections)
        target_compile_definitions(${LIB_NAME} PUBLIC CCSDS_MCU)
        set_target_properties(${LIB_NAME} PROPERTIES
            POSITION_INDEPENDENT_CODE OFF
            OUTPUT_NAME ccsdspack
            ARCHIVE_OUTPUT_DIRECTORY ${LIBRARY_OUTPUT_DIR}
        )
    else()
        set_target_properties(${LIB_NAME} PROPERTIES
            VERSION ${MAJOR}.${MINOR}.${PATCH}
            SOVERSION ${MAJOR}
            OUTPUT_NAME ccsdspack
            ARCHIVE_OUTPUT_DIRECTORY ${LIBRARY_OUTPUT_DIR}
            LIBRARY_OUTPUT_DIRECTORY ${LIBRARY_OUTPUT_DIR}
            RUNTIME_OUTPUT_DIRECTORY ${BINARY_OUTPUT_DIR}
        )
    endif()

    if(WIN32)
        set_target_properties(${LIB_NAME} PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()
endif()

if(CCSDSPACK_BUILD_C_TESTS)
    enable_testing()
    add_executable(CCSDSPack_c_core_test
        "${CMAKE_SOURCE_DIR}/test/c/test_c_core.c"
    )
    target_link_libraries(CCSDSPack_c_core_test PRIVATE ${C_CORE_NAME})
    set_target_properties(CCSDSPack_c_core_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(NAME ccsdspack_c_core COMMAND CCSDSPack_c_core_test)
    add_executable(CCSDSPack_c_stream_receiver_test
        "${CMAKE_SOURCE_DIR}/test/c/test_stream_receiver.c"
    )
    target_link_libraries(CCSDSPack_c_stream_receiver_test PRIVATE ${C_CORE_NAME})
    add_test(NAME ccsdspack_c_stream_receiver COMMAND CCSDSPack_c_stream_receiver_test)
    add_executable(CCSDSPack_c_packet_parts_test
        "${CMAKE_SOURCE_DIR}/test/c/test_packet_parts.c"
    )
    target_link_libraries(CCSDSPack_c_packet_parts_test PRIVATE ${C_CORE_NAME})
    add_test(NAME ccsdspack_c_packet_parts COMMAND CCSDSPack_c_packet_parts_test)
endif()

if(CCSDSPACK_BUILD_CPP AND NOT CCSDSPACK_BUILD_MCU)
    option(ENABLE_TESTER "Build the CCSDSPack tester executable" ON)
    option(ENABLE_ENCODER "Build the CCSDSPack encoder executable" ON)
    option(ENABLE_DECODER "Build the CCSDSPack decoder executable" ON)
    option(ENABLE_VALIDATOR "Build the CCSDSPack validator executable" ON)
    option(CCSDSPACK_ENABLE_FUZZING "Build bounded Clang/libFuzzer robustness targets" OFF)
    option(CCSDSPACK_BUILD_BENCHMARKS "Build non-gating performance/equivalence benchmarks" OFF)
    message(STATUS "  -DENABLE_TESTER=${ENABLE_TESTER}")
    message(STATUS "  -DENABLE_ENCODER=${ENABLE_ENCODER}")
    message(STATUS "  -DENABLE_DECODER=${ENABLE_DECODER}")
    message(STATUS "  -DENABLE_VALIDATOR=${ENABLE_VALIDATOR}")
    message(STATUS "  -DCCSDSPACK_ENABLE_FUZZING=${CCSDSPACK_ENABLE_FUZZING}")
    message(STATUS "  -DCCSDSPACK_BUILD_BENCHMARKS=${CCSDSPACK_BUILD_BENCHMARKS}")

    if(ENABLE_TESTER)
        include(${CMAKE_SOURCE_DIR}/cmake/tester.cmake)
    endif()
    if(ENABLE_ENCODER)
        include(${CMAKE_SOURCE_DIR}/cmake/encoder.cmake)
    endif()
    if(ENABLE_DECODER)
        include(${CMAKE_SOURCE_DIR}/cmake/decoder.cmake)
    endif()
    if(ENABLE_VALIDATOR)
        include(${CMAKE_SOURCE_DIR}/cmake/validator.cmake)
    endif()
    if(CCSDSPACK_ENABLE_FUZZING)
        include(${CMAKE_SOURCE_DIR}/cmake/fuzz.cmake)
    endif()
    if(CCSDSPACK_BUILD_BENCHMARKS)
        include(${CMAKE_SOURCE_DIR}/cmake/performance.cmake)
    endif()
endif()

set(CCSDSPACK_INSTALL_TARGETS ${C_CORE_NAME})
if(CCSDSPACK_BUILD_CPP)
    list(APPEND CCSDSPACK_INSTALL_TARGETS ${LIB_NAME})
endif()

if(CCSDSPACK_BUILD_MCU)
    install(TARGETS ${CCSDSPACK_INSTALL_TARGETS}
        EXPORT CCSDSPackTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
else()
    install(TARGETS ${CCSDSPACK_INSTALL_TARGETS}
        EXPORT CCSDSPackTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
endif()

# The CLI's exec_utils.h is internal to executables, not part of the library.
if(NOT CCSDSPACK_BUILD_CPP)
    install(DIRECTORY ${INCLUDE_DIR}/ccsdspack/c/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/ccsdspack/c
        FILES_MATCHING PATTERN "*.h"
    )
elseif(CCSDSPACK_BUILD_MCU)
    install(DIRECTORY ${INCLUDE_DIR}/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.h"
        PATTERN "CCSDSConfig.h" EXCLUDE
        PATTERN "exec_utils.h" EXCLUDE
    )
else()
    install(DIRECTORY ${INCLUDE_DIR}/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.h"
        PATTERN "exec_utils.h" EXCLUDE
    )
endif()

include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CCSDSPackConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/CCSDSPackConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/CCSDSPack"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/CCSDSPackConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(EXPORT CCSDSPackTargets
    NAMESPACE ccsdspack::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/CCSDSPack"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/CCSDSPackConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/CCSDSPackConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/CCSDSPack"
)

include(${CMAKE_SOURCE_DIR}/cmake/cpack.cmake)
