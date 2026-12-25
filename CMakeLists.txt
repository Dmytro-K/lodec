# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026, Dmytro-K

cmake_minimum_required(VERSION 4.2.3)

macro (dbg VARIABLE)
    message("${VARIABLE}: ${${VARIABLE}}")
endmacro (dbg VARIABLE)

project(lodec
    VERSION 0.0.1
    LANGUAGES C)

include(GNUInstallDirs)

option(LODEC_BUILD_DOCS "Enable the Doxygen documentation target" OFF)
option(LODEC_ENABLE_LNS8 "Build the LNS8 implementation" ON)
option(LODEC_ENABLE_DLNS8 "Build the integer differential DLNS8 implementation" ON)
option(LODEC_ENABLE_ADLNS8 "Build the variable-length differential ADLNS8 implementation" ON)
option(LODEC_ENABLE_ADLNS_SCALED "Build the block-scaled differential ADLNS implementation" ON)
option(LODEC_ENABLE_LNSF8 "Build the LNSF8 (double log/exp) implementation" ON)
option(LODEC_ENABLE_DLNSF8 "Build the experimental differential DLNSF8 implementation" ON)
option(LODEC_ENABLE_LNS16 "Build the LNS16 implementation" ON)

if(NOT LODEC_ENABLE_LNS8 AND NOT LODEC_ENABLE_LNSF8 AND NOT LODEC_ENABLE_DLNSF8
        AND NOT LODEC_ENABLE_DLNS8 AND NOT LODEC_ENABLE_ADLNS8 AND NOT LODEC_ENABLE_ADLNS_SCALED
        AND NOT LODEC_ENABLE_LNS16)
    message(FATAL_ERROR "At least one LNS format must be enabled")
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if (WIN32)
    set(ENV{HOME} "$ENV{USERPROFILE}")
endif (WIN32)

if (WIN32)
    set(ADDITIONAL_FLAGS WIN32)
else (WIN32)
    set(ADDITIONAL_FLAGS)
endif (WIN32)

set(COMPILER_LIST ${CMAKE_C_COMPILER_ID} ${CMAKE_CXX_COMPILER_ID})
list(GET COMPILER_LIST 0 COMPILER_ID)

if("${COMPILER_ID}" STREQUAL "Clang")
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -march=native -mtune=native -ftree-vectorize -funroll-loops")
elseif("${COMPILER_ID}" STREQUAL "GNU")
    # using GCC
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -Wconversion -pedantic")
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -g0 -O3 -march=native -mtune=native -ftree-vectorize -funroll-loops -flto -flto-partition=none -ffat-lto-objects")
    # set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -ftree-parallelize-loops=32")
    # set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -fopenmp")
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -mavx")
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -mprefer-vector-width=512")
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -ffast-math")
    # set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -fprofile-generate")
    # set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -fprofile-use")
    # set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -pg")
    # set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -ggdb3")
    set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -ggdb3")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-Map=${PROJECT_NAME}.map")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -Wl,-O2,--sort-common,--as-needed,-z,relro,-z,now,--copy-dt-needed-entries,-flto")
    #target_link_libraries(${PROJECT_NAME} stdc++fs)
    add_definitions(-D__GNU_GCC__)
elseif("${COMPILER_ID}" STREQUAL "Intel")
    # using Intel C++
elseif("${COMPILER_ID}" STREQUAL "MSVC")
    # using Visual Studio C++
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /MP")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} /MAP:${PROJECT_NAME}.map")
endif("${COMPILER_ID}" STREQUAL "Clang")

set(CMAKE_CXX_FLAGS "${CMAKE_C_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
set(CMAKE_CXX_FLAGS_DEBUG_INIT "${CMAKE_C_FLAGS_DEBUG_INIT}")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")
set(CMAKE_CXX_FLAGS_RELEASE_INIT "${CMAKE_C_FLAGS_RELEASE_INIT}")
set(CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_MINSIZEREL}")
set(CMAKE_CXX_FLAGS_MINSIZEREL_INIT "${CMAKE_C_FLAGS_MINSIZEREL_INIT}")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO}")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT "${CMAKE_C_FLAGS_RELWITHDEBINFO_INIT}")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

include_directories(
    lib/getopt-plus/getopt-plus
)

set(SRCS
    src/io.c
    src/lodec.c
    src/main.c
    
    lib/getopt-plus/getopt-plus/getopt-plus.c
)

set(LODEC_ENABLE_LNS8_VALUE 0)
if(LODEC_ENABLE_LNS8)
    list(APPEND SRCS src/lns8.c)
    set(LODEC_ENABLE_LNS8_VALUE 1)
endif()

set(LODEC_ENABLE_DLNS8_VALUE 0)
if(LODEC_ENABLE_DLNS8)
    list(APPEND SRCS src/dlns8.c)
    set(LODEC_ENABLE_DLNS8_VALUE 1)
endif()

set(LODEC_ENABLE_ADLNS8_VALUE 0)
if(LODEC_ENABLE_ADLNS8)
    list(APPEND SRCS src/adlns8.c src/block.c)
    set(LODEC_ENABLE_ADLNS8_VALUE 1)
endif()

set(LODEC_ENABLE_ADLNS_SCALED_VALUE 0)
if(LODEC_ENABLE_ADLNS_SCALED)
    list(APPEND SRCS src/adlns_scaled.c)
    set(LODEC_ENABLE_ADLNS_SCALED_VALUE 1)
endif()

set(LODEC_ENABLE_LNSF8_VALUE 0)
if(LODEC_ENABLE_LNSF8)
    list(APPEND SRCS src/lnsf8.c)
    set(LODEC_ENABLE_LNSF8_VALUE 1)
endif()

set(LODEC_ENABLE_DLNSF8_VALUE 0)
if(LODEC_ENABLE_DLNSF8)
    list(APPEND SRCS src/dlnsf8.c)
    set(LODEC_ENABLE_DLNSF8_VALUE 1)
endif()

set(LODEC_ENABLE_LNS16_VALUE 0)
if(LODEC_ENABLE_LNS16)
    list(APPEND SRCS src/lns16.c)
    set(LODEC_ENABLE_LNS16_VALUE 1)
endif()

if(LODEC_ENABLE_LNS8 OR LODEC_ENABLE_LNS16)
    list(APPEND SRCS src/lns_math.c)
endif()

set(HDRS
    src/adlns8.h
    src/adlns_scaled.h
    src/base.h
    src/block.h
    src/dlns8.h
    src/dlnsf8.h
    src/dpcm.h
    src/io.h
    src/lns16.h
    src/lns8.h
    src/lns_math.h
    src/lnsf8.h
    src/lodec.h
    src/lodec_config.h
    src/util.h
    
    lib/getopt-plus/getopt-plus/getopt-plus.h
)

add_executable(${PROJECT_NAME} ${SRCS} ${HDRS})

target_compile_definitions(${PROJECT_NAME} PRIVATE
    LODEC_ENABLE_LNS8=${LODEC_ENABLE_LNS8_VALUE}
    LODEC_ENABLE_DLNS8=${LODEC_ENABLE_DLNS8_VALUE}
    LODEC_ENABLE_ADLNS8=${LODEC_ENABLE_ADLNS8_VALUE}
    LODEC_ENABLE_ADLNS_SCALED=${LODEC_ENABLE_ADLNS_SCALED_VALUE}
    LODEC_ENABLE_LNSF8=${LODEC_ENABLE_LNSF8_VALUE}
    LODEC_ENABLE_DLNSF8=${LODEC_ENABLE_DLNSF8_VALUE}
    LODEC_ENABLE_LNS16=${LODEC_ENABLE_LNS16_VALUE}
)

find_package(SndFile CONFIG QUIET)
if(TARGET SndFile::sndfile)
    set(SNDFILE_TARGET SndFile::sndfile)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SNDFILE REQUIRED IMPORTED_TARGET sndfile)
    set(SNDFILE_TARGET PkgConfig::SNDFILE)
endif()

target_link_libraries(${PROJECT_NAME} PUBLIC ${SNDFILE_TARGET})

if(UNIX)
    target_link_libraries(${PROJECT_NAME} PRIVATE m)
endif()

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

set(SRC_IDE
    .clang-format
    .clang-tidy
    .gitignore
    .github/docker/lodec-ci.Dockerfile
    .github/workflows/README.md
    .github/workflows/build_ci_image.yml
    .github/workflows/build_cmake.yml
    AGENTS.md
    CHANGELOG.md
    LICENSE
    README.md
    VERSION.txt
)

list(REMOVE_DUPLICATES SRC_IDE)

add_custom_target(target_for_ide SOURCES ${SRC_IDE})

set(SRC_TESTS
)

add_custom_target(tests SOURCES ${SRC_TESTS})

if(LODEC_BUILD_DOCS)
    find_package(Doxygen REQUIRED)

    set(DOXYGEN_EXTRACT_ALL YES)
    set(DOXYGEN_EXTRACT_STATIC YES)
    set(DOXYGEN_GENERATE_LATEX NO)
    set(DOXYGEN_OPTIMIZE_OUTPUT_FOR_C YES)
    set(DOXYGEN_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/docs")
    set(DOXYGEN_PREDEFINED DOXYGEN)
    set(DOXYGEN_PROJECT_NAME "${PROJECT_NAME}")
    set(DOXYGEN_RECURSIVE YES)
    set(DOXYGEN_WARN_AS_ERROR YES)
    set(DOXYGEN_WARN_IF_DOC_ERROR YES)
    set(DOXYGEN_WARN_IF_UNDOCUMENTED YES)

    doxygen_add_docs(docs ALL
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/lib/getopt-plus"
        COMMENT "Generate API documentation with Doxygen"
    )
endif()
