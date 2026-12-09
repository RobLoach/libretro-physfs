cmake_minimum_required(VERSION 3.14)
project(libretro_physfs
    DESCRIPTION "libretro_physfs: Read the content of a libretro core through PhysicsFS"
    HOMEPAGE_URL "https://github.com/robloach/libretro-physfs"
    VERSION 0.1.0
    LANGUAGES C
)

# libretro_physfs
add_library(libretro_physfs INTERFACE)
add_library(libretro_physfs::libretro_physfs ALIAS libretro_physfs)
target_include_directories(libretro_physfs INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# Options
if ("${CMAKE_SOURCE_DIR}" STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}")
    set(LIBRETRO_PHYSFS_IS_MAIN TRUE)
else()
    set(LIBRETRO_PHYSFS_IS_MAIN FALSE)
endif()
option(LIBRETRO_PHYSFS_BUILD_TESTS "Build the libretro_physfs test suite" ${LIBRETRO_PHYSFS_IS_MAIN})
option(LIBRETRO_PHYSFS_BUILD_EXAMPLE "Build the libretro_physfs example core" ${LIBRETRO_PHYSFS_IS_MAIN})

# Dependencies of the tests and the example
if (LIBRETRO_PHYSFS_BUILD_TESTS OR LIBRETRO_PHYSFS_BUILD_EXAMPLE)
    # The example core is a shared library, which a static PhysFS can only go into when it
    # is position independent.
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/libretro.cmake)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/physfs.cmake)
endif()

# Example
if (LIBRETRO_PHYSFS_BUILD_EXAMPLE)
    add_subdirectory(example)
endif()

# Testing
if (LIBRETRO_PHYSFS_BUILD_TESTS)
    include(CTest)
    enable_testing()
    if (BUILD_TESTING)
        # Always print verbose output when tests fail if run using `make test`.
        list(APPEND CMAKE_CTEST_ARGUMENTS "--output-on-failure")
        add_subdirectory(test)
    endif()
endif()
