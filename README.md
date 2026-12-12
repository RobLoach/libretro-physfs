# libretro_physfs

A single-header C library for libretro cores to read their content through [PhysicsFS](https://github.com/icculus/physfs).

It mounts what the frontend gives to `retro_load_game()` into PhysFS, whether that is an archive, a directory or a plain file, along with the frontend's save, system and other directories, and provides a read-only [libretro](https://www.libretro.com) VFS interface to read the files inside of it with.

The content is a regular PhysFS mount, so `PHYSFS_openRead()` and anything else built on PhysFS reads from it too.

## Usage

Define `LIBRETRO_PHYSFS_IMPLEMENTATION` before including [`libretro_physfs.h`](libretro_physfs.h) in one source file.

``` c
#include "libretro.h"

#define LIBRETRO_PHYSFS_IMPLEMENTATION
#include "libretro_physfs.h"

static retro_environment_t environ_cb;

void retro_set_environment(retro_environment_t cb) {
    environ_cb = cb;
}

void retro_get_system_info(struct retro_system_info* info) {
    // ...

    info->valid_extensions = "zip";

    // Avoid extracting archives.
    info->block_extract = true;

    // When need_fullpath is true, will allow pointing to a non-archive file,
    // and mounting its directory.
    info->need_fullpath = false;
}

bool retro_load_game(const struct retro_game_info* game) {
    // Mount the content as the root of the PhysFS tree.
    if (!libretro_physfs_load_game(environ_cb, game)) {
        return false;
    }

    // Read a file from inside of it, with the libretro VFS API.
    struct retro_vfs_interface* vfs = libretro_physfs_vfs_interface();
    struct retro_vfs_file_handle* file = vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
    if (file == NULL) {
        libretro_physfs_unload_game();
        return false;
    }

    char buffer[64];
    int64_t read = vfs->read(file, buffer, sizeof(buffer));
    vfs->close(file);

    return read >= 0;
}

void retro_unload_game(void) {
    libretro_physfs_unload_game();
}
```

### Mount

`libretro_physfs_load_game()` mounts the content as the root of the PhysFS tree. It takes the first of these that works:

| Content | Mounted |
| --- | --- |
| The data of an archive that PhysFS supports, such as a zip file | The archive, from a copy of the data that is kept until the content is unloaded. When the frontend keeps the data around itself, as `RETRO_ENVIRONMENT_SET_CONTENT_INFO_OVERRIDE` can ask with `persistent_data`, it is read from where it is instead. |
| A path to an archive, such as `game.zip` | The archive, so `./hello.txt` is the `hello.txt` inside of it. |
| A path to a directory, such as `game/` | The directory. |
| A path to any other file, such as `game/main.lua` | The directory that the file is in, so `./main.lua` is the file, and what is next to it can be read too. |

How PhysFS opens paths is up to how it is built. See [PhysFS for libretro](#physfs-for-libretro).

What the frontend gives is up to the core's `need_fullpath`. `libretro_physfs_load_game()` asks the frontend with `RETRO_ENVIRONMENT_GET_GAME_INFO_EXT`, which takes any `RETRO_ENVIRONMENT_SET_CONTENT_INFO_OVERRIDE` into account, and calls `retro_get_system_info()` when the frontend can't tell:

- Without `need_fullpath`, as above, the frontend loads the whole content into memory, and that data is what gets mounted. It doesn't have to give a path at all, so only archives are sure to load.
- With `need_fullpath`, the frontend gives the path, and the data is left alone. The archive is then read from disk as it is needed, and a directory or any other file can be loaded too.
- Set `block_extract` either way. Without it, the frontend may extract an archive and give a file from inside of it instead.

`libretro_physfs_load_game()` initializes PhysFS, and `libretro_physfs_unload_game()` deinitializes it. To set PhysFS up some other way, call `PHYSFS_init()` ahead of loading. Unloading then only unmounts what loading mounted, and leaves PhysFS for the core to deinitialize.

PhysFS refuses to unmount what still has a file open. `libretro_physfs_unload_game()` then returns `false` and keeps track of what is left, so calling it again once the file is closed finishes the job.

### Without retro_load_game()

When something else has the content at hand, such as a framework that wraps `retro_load_game()`, mount it from its path or its data with `libretro_physfs_load_content()`. It does the same as `libretro_physfs_load_game()`, trying the data first, and copying it.

``` c
if (!libretro_physfs_load_content(environ_cb, path, data, size)) {
    return false;
}
```

### Directories

The directories of the frontend are mounted next to the content, for those that it has. They come after the content in the search path, so the content wins where it has a directory of the same name.

| Directory | Mounted as |
| --- | --- |
| Save directory (`RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY`) | `/saves` |
| System directory (`RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY`) | `/system` |
| Core assets directory (`RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY`) | `/assets` |
| Playlist directory (`RETRO_ENVIRONMENT_GET_PLAYLIST_DIRECTORY`) | `/playlists` |
| Directory that the core is in (`RETRO_ENVIRONMENT_GET_LIBRETRO_PATH`) | Left out |

Change where they are mounted with the [configuration](#configuration) defines, such as `#define LIBRETRO_PHYSFS_SAVE_DIRECTORY "libretro/saves"`, or leave one out with `NULL`.

They are mounted for reading, like everything else. To write a save, use the path from `RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY` directly, or set it as the PhysFS write directory with `PHYSFS_setWriteDir()`.

### With libretro-common

Hand the interface to libretro-common's wrappers, and its `filestream_*()`, `path_*()` and `retro_opendir()` functions read from the content.

``` c
struct retro_vfs_interface_info info = { 3, NULL };
if (libretro_physfs_vfs_interface_info(&info)) {
    filestream_vfs_init(&info);
    path_vfs_init(&info);
    dirent_vfs_init(&info);
}
```

## API

``` c
bool libretro_physfs_load_game(retro_environment_t environ_cb, const struct retro_game_info* game);
bool libretro_physfs_load_content(retro_environment_t environ_cb, const char* path, const void* data, size_t size);
bool libretro_physfs_unload_game(void);
struct retro_vfs_interface* libretro_physfs_vfs_interface(void);
bool libretro_physfs_vfs_interface_info(struct retro_vfs_interface_info* info);
```

## The VFS interface

It provides VFS API v1 to v4, read-only.

| Calls | Behavior |
| --- | --- |
| `open`, `close`, `get_path`, `size`, `tell`, `seek`, `read` | Read a file. `open` only takes `RETRO_VFS_FILE_ACCESS_READ`. |
| `stat`, `stat_64` | Describe a file or directory. The size from `stat` is 32-bit, so a file over 2 GB is reported as 2 GB. `stat_64` gives the real one. |
| `opendir`, `readdir`, `dirent_get_name`, `dirent_is_dir`, `closedir` | List a directory. `.` and `..` are never listed. Without `include_hidden`, names with a leading `.` are left out. |
| `write`, `truncate`, `remove`, `rename`, `mkdir` | Always fail, with `PHYSFS_ERR_READ_ONLY`. |

Paths are cleaned up into what PhysFS accepts: back slashes become forward slashes, leading and repeated slashes and `.` are dropped, and `..` is resolved. So `./sub/hello.txt`, `/sub//hello.txt` and `sub\hello.txt` all name the same file. A path that is empty, or climbs above the root of the content, is refused.

When a call fails, `PHYSFS_getLastErrorCode()` tells why.

## Configuration

Define these before including `libretro_physfs.h` to change how it behaves.

| Define | Default | Description |
| --- | --- | --- |
| `LIBRETRO_PHYSFS_VFS_VERSION` | `4` | The VFS API version to provide, from `1` to `4`. `libretro.h` has no version macro, so lower this when building against one that is too old to have the newer `retro_vfs_interface` fields. |
| `LIBRETRO_PHYSFS_LIBRETRO_H` | `"libretro.h"` | The libretro header to include. |
| `LIBRETRO_PHYSFS_PHYSFS_H` | `"physfs.h"` | The PhysFS header that the implementation includes. |
| `LIBRETRO_PHYSFS_API` | empty | Prefix for the function declarations and definitions, such as `static`. |
| `LIBRETRO_PHYSFS_MALLOC(size)` | `malloc(size)` | Allocates memory. |
| `LIBRETRO_PHYSFS_FREE(pointer)` | `free(pointer)` | Frees memory. |
| `LIBRETRO_PHYSFS_SAVE_DIRECTORY` | `"saves"` | Where the save directory is mounted. `NULL` leaves it out. |
| `LIBRETRO_PHYSFS_SYSTEM_DIRECTORY` | `"system"` | Where the system directory is mounted. `NULL` leaves it out. |
| `LIBRETRO_PHYSFS_ASSETS_DIRECTORY` | `"assets"` | Where the core assets directory is mounted. `NULL` leaves it out. |
| `LIBRETRO_PHYSFS_PLAYLIST_DIRECTORY` | `"playlists"` | Where the playlist directory is mounted. `NULL` leaves it out. |
| `LIBRETRO_PHYSFS_CORE_DIRECTORY` | `NULL` | Where the directory that the core is in is mounted. `NULL` leaves it out. |

Which archives can be mounted is up to how PhysFS is built. A file is only treated as a plain file when none of its archivers accept it, and some of them accept nearly anything, so build PhysFS with just the formats that the core loads.

## PhysFS for libretro

PhysFS has a libretro platform, which reads and writes every file through the VFS of the frontend, rather than with the file functions of the system. That reaches paths that only the frontend can open, such as `saf://` on Android. It is in the `main` branch of PhysFS, and not in the 3.2.0 release. Build PhysFS with `__LIBRETRO__` defined to use it, along with `rthreads.c` of [libretro-common](https://github.com/libretro/libretro-common), or with `PHYSFS_PLATFORM_LIBRETRO_NO_THREADS` defined. [`cmake/physfs.cmake`](cmake/physfs.cmake) does so for the tests and the example.

`libretro_physfs_load_game()` hands the environment callback to PhysFS when it is built that way, so there is nothing else to set up. It then needs:

- An environment callback
- A frontend with VFS API v3

## CMake

The `libretro_physfs::libretro_physfs` target only adds the include directory for `libretro_physfs.h`. It doesn't provide `libretro.h` or link PhysFS, so add those too.

``` cmake
include(FetchContent)
FetchContent_Declare(physfs
    GIT_REPOSITORY https://github.com/icculus/physfs.git
    GIT_TAG release-3.2.0
)
FetchContent_Declare(libretro_physfs
    GIT_REPOSITORY https://github.com/RobLoach/libretro-physfs.git
    GIT_TAG master
)
FetchContent_MakeAvailable(physfs libretro_physfs)

target_link_libraries(my_core PRIVATE libretro_physfs::libretro_physfs PhysFS::PhysFS)
```

The tests and the example are only built when libretro_physfs is the top-level project. Set `LIBRETRO_PHYSFS_BUILD_TESTS` and `LIBRETRO_PHYSFS_BUILD_EXAMPLE` to change that.

## Example

[`example/`](example) is a libretro core that mounts the content it is loaded with, lists it, and has the frontend show the text of its `hello.txt` as a message. Load it with the archive, or with the `hello.txt` of the [`example/content`](example/content) directory.

``` sh
cmake -B build
cmake --build build
retroarch -L build/example/libretro_physfs_example_libretro.so build/example/content.zip
retroarch -L build/example/libretro_physfs_example_libretro.so example/content/hello.txt
```

## Tests

After building, run the tests with `ctest --test-dir build --output-on-failure`.

## License

Unless stated otherwise, all works are:

- Copyright (c) 2026 [Rob Loach](https://robloach.net)

... and licensed under:

- [zlib License](LICENSE)
