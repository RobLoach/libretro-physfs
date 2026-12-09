# libretro-common

if (NOT TARGET libretro)
    include(FetchContent)
    FetchContent_Declare(
        libretro-common
        URL https://github.com/libretro/libretro-common/archive/ae22debd425c33fe355ac2e51d9a140d7e8b3fa6.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_GetProperties(libretro-common)
    if (NOT libretro-common_POPULATED)
        # libretro-common has no CMakeLists.txt, so there is nothing to add as a subdirectory.
        FetchContent_Populate(libretro-common)
    endif()
    set(LIBRETRO_COMMON_DIR ${libretro-common_SOURCE_DIR})

    add_library(libretro INTERFACE)
    target_include_directories(libretro INTERFACE ${LIBRETRO_COMMON_DIR}/include)

    # VFS_FRONTEND has the implementation take the handles of libretro.h, the way a frontend
    # builds it, so that its functions fit into a retro_vfs_interface as they are.
    add_library(libretro-vfs STATIC
        ${LIBRETRO_COMMON_DIR}/vfs/vfs_implementation.c
        ${LIBRETRO_COMMON_DIR}/file/file_path.c
        ${LIBRETRO_COMMON_DIR}/compat/compat_strl.c
        ${LIBRETRO_COMMON_DIR}/time/rtime.c
    )
    target_compile_definitions(libretro-vfs PUBLIC VFS_FRONTEND)
    target_link_libraries(libretro-vfs PUBLIC libretro)
endif()
