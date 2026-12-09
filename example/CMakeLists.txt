# libretro_physfs_example_libretro
#
# A libretro core, named the way frontends expect: without a "lib" prefix, and ending in
# "_libretro".
add_library(libretro_physfs_example MODULE libretro_physfs_example.c)
set_target_properties(libretro_physfs_example PROPERTIES
    PREFIX ""
    OUTPUT_NAME "libretro_physfs_example_libretro"
    C_STANDARD 99
    C_VISIBILITY_PRESET hidden
)
target_link_libraries(libretro_physfs_example PRIVATE
    libretro_physfs
    libretro
    physfs-static
)

if(MSVC)
    target_compile_options(libretro_physfs_example PRIVATE /W4)
else()
    target_compile_options(libretro_physfs_example PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The content to load with the core.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/content.zip ${CMAKE_CURRENT_BINARY_DIR}/content.zip COPYONLY)
