# Resources
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/resources/ DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/resources/)

# Content without a directory in its path, which is looked for in the working directory.
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/resources/hello.txt DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# Builds the tests against a version of the VFS API, as LIBRETRO_PHYSFS_VFS_VERSION leaves out
# everything that is newer, along with any other definitions.
function(libretro_physfs_add_test TEST_NAME VFS_VERSION)
    add_executable(${TEST_NAME} libretro_physfs_test.c)
    target_compile_definitions(${TEST_NAME} PRIVATE LIBRETRO_PHYSFS_VFS_VERSION=${VFS_VERSION} ${ARGN})
    target_link_libraries(${TEST_NAME} PUBLIC
        libretro_physfs
        libretro-vfs
        physfs-static
    )

    # C99
    set_property(TARGET ${TEST_NAME} PROPERTY C_STANDARD 99)

    # Warnings as errors
    if(MSVC)
        target_compile_options(${TEST_NAME} PRIVATE /W4 /WX)
    else()
        target_compile_options(${TEST_NAME} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endfunction()

foreach(VFS_VERSION 1 2 3 4)
    libretro_physfs_add_test(libretro_physfs_test_v${VFS_VERSION} ${VFS_VERSION})
endforeach()

# The directories of the frontend, and of the core, mounted elsewhere.
libretro_physfs_add_test(libretro_physfs_test_mount_points 3
    LIBRETRO_PHYSFS_TEST_MOUNT_POINTS
    LIBRETRO_PHYSFS_SAVE_DIRECTORY="libretro/saves"
    LIBRETRO_PHYSFS_SYSTEM_DIRECTORY=NULL
    LIBRETRO_PHYSFS_CORE_DIRECTORY="libretro/core"
)
