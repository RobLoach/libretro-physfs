/**********************************************************************************************
*
*   libretro_physfs - Read the content of a libretro core through PhysFS.
*
*   Mounts what the frontend gives to retro_load_game() into PhysFS, along with the frontend's
*   directories, and provides a read-only libretro VFS interface to read the files with.
*
*   Copyright 2026 Rob Loach (@RobLoach)
*
*   DEPENDENCIES:
*       libretro.h https://github.com/libretro/libretro-common/blob/master/include/libretro.h
*       physfs https://github.com/icculus/physfs
*
*   USAGE:
*       #define LIBRETRO_PHYSFS_IMPLEMENTATION
*       #include "libretro_physfs.h"
*
*       bool retro_load_game(const struct retro_game_info* game) {
*           if (!libretro_physfs_load_game(environ_cb, game)) {
*               return false;
*           }
*
*           struct retro_vfs_interface* vfs = libretro_physfs_vfs_interface();
*           struct retro_vfs_file_handle* file = vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
*           ...
*       }
*
*       void retro_unload_game(void) {
*           libretro_physfs_unload_game();
*       }
*
*   CONFIGURATION:
*       LIBRETRO_PHYSFS_VFS_VERSION
*           The libretro VFS API version to provide, from 1 to 4. Defaults to 4. Lower it when
*           the libretro.h in use is too old to have the newer retro_vfs_interface fields.
*       LIBRETRO_PHYSFS_LIBRETRO_H
*           The libretro header to include. Defaults to "libretro.h".
*       LIBRETRO_PHYSFS_PHYSFS_H
*           The PhysFS header that the implementation includes. Defaults to "physfs.h".
*       LIBRETRO_PHYSFS_API
*           Prefix for the function declarations and definitions, such as `static`.
*       LIBRETRO_PHYSFS_MALLOC(size), LIBRETRO_PHYSFS_FREE(pointer)
*           The allocator. Defaults to malloc() and free().
*       LIBRETRO_PHYSFS_SAVE_DIRECTORY, LIBRETRO_PHYSFS_SYSTEM_DIRECTORY,
*       LIBRETRO_PHYSFS_ASSETS_DIRECTORY, LIBRETRO_PHYSFS_PLAYLIST_DIRECTORY,
*       LIBRETRO_PHYSFS_CORE_DIRECTORY
*           Where the directories of the frontend, and the directory of the core, are mounted.
*           Defaults to "saves", "system", "assets", "playlists", and NULL. NULL leaves one out.
*
*   LICENSE: zlib/libpng
*
*   libretro_physfs is licensed under an unmodified zlib/libpng license, which is an OSI-certified,
*   BSD-like license that allows static linking with closed source software:
*
*   This software is provided "as-is", without any express or implied warranty. In no event
*   will the authors be held liable for any damages arising from the use of this software.
*
*   Permission is granted to anyone to use this software for any purpose, including commercial
*   applications, and to alter it and redistribute it freely, subject to the following restrictions:
*
*     1. The origin of this software must not be misrepresented; you must not claim that you
*     wrote the original software. If you use this software in a product, an acknowledgment
*     in the product documentation would be appreciated but is not required.
*
*     2. Altered source versions must be plainly marked as such, and must not be misrepresented
*     as being the original software.
*
*     3. This notice may not be removed or altered from any source distribution.
*
**********************************************************************************************/

#ifndef LIBRETRO_PHYSFS_H_
#define LIBRETRO_PHYSFS_H_

#include <stdbool.h> // bool
#include <stddef.h> // NULL, size_t

#ifndef LIBRETRO_PHYSFS_LIBRETRO_H
#define LIBRETRO_PHYSFS_LIBRETRO_H "libretro.h"
#endif
#include LIBRETRO_PHYSFS_LIBRETRO_H

#ifndef LIBRETRO_PHYSFS_API
    #define LIBRETRO_PHYSFS_API
#endif

/**
 * The libretro VFS API version that libretro_physfs_vfs_interface() provides.
 *
 * libretro.h has no version macro to detect which retro_vfs_interface fields exist, so lower
 * this when building against a libretro.h that predates the newer ones.
 */
#ifndef LIBRETRO_PHYSFS_VFS_VERSION
#define LIBRETRO_PHYSFS_VFS_VERSION 4
#endif

#if LIBRETRO_PHYSFS_VFS_VERSION < 1 || LIBRETRO_PHYSFS_VFS_VERSION > 4
    #error "LIBRETRO_PHYSFS_VFS_VERSION must be between 1 and 4"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Mounts the content that the frontend loaded as the root of the PhysFS tree.
 *
 * Call it from retro_load_game(), or from retro_load_game_special() with one of its contents.
 * What gets mounted is the first of these that works:
 * - The data of the content, when it is an archive that PhysFS supports, such as a zip file.
 *   A copy of it is kept until it is unloaded, unless the frontend keeps the data around, as
 *   it tells with `persistent_data` of RETRO_ENVIRONMENT_GET_GAME_INFO_EXT.
 * - The path of the content, when it is an archive or a directory.
 * - The directory that the path of the content is in, when it is any other file, so that the
 *   file and what is next to it can be read by name.
 *
 * The directories of the frontend are mounted next to the content, for those that it has:
 * - The save directory as LIBRETRO_PHYSFS_SAVE_DIRECTORY, "saves" by default.
 * - The system directory as LIBRETRO_PHYSFS_SYSTEM_DIRECTORY, "system" by default.
 * - The core assets directory as LIBRETRO_PHYSFS_ASSETS_DIRECTORY, "assets" by default.
 * - The playlist directory as LIBRETRO_PHYSFS_PLAYLIST_DIRECTORY, "playlists" by default.
 * - The directory that the core is in as LIBRETRO_PHYSFS_CORE_DIRECTORY, left out by default.
 *
 * What the frontend gives is up to the core's `need_fullpath`: the data of the content without
 * it, where the path may be missing, and the path with it, where the data is left alone. This
 * asks the frontend with RETRO_ENVIRONMENT_GET_GAME_INFO_EXT, which takes the overrides of
 * RETRO_ENVIRONMENT_SET_CONTENT_INFO_OVERRIDE into account, and calls retro_get_system_info()
 * when the frontend can't tell. Set `block_extract` either way, to keep the frontend from
 * extracting an archive.
 *
 * PhysFS is initialized when it isn't already. It can be initialized ahead of this, to set it
 * up some other way, and is then left for the core to deinitialize.
 *
 * PhysFS that is built for its libretro platform, with `__LIBRETRO__` defined, is given the
 * environment callback, and reads everything through the VFS of the frontend. That takes a
 * frontend with VFS API v3, and reaches paths that only the frontend can open.
 *
 * @param environ_cb The environment callback, to ask for the frontend's directories. May be
 *                   NULL, to only mount the content, unless PhysFS is built for its libretro
 *                   platform, which can't do without it.
 * @param game The content, as given to retro_load_game().
 *
 * @return True when the content was mounted. False otherwise, which leaves things as they are
 *         after libretro_physfs_unload_game().
 *
 * @see libretro_physfs_unload_game()
 * @see libretro_physfs_vfs_interface()
 */
LIBRETRO_PHYSFS_API bool libretro_physfs_load_game(retro_environment_t environ_cb, const struct retro_game_info* game);

/**
 * Mounts content as the root of the PhysFS tree, from its path or its data.
 *
 * Does what libretro_physfs_load_game() does, for when it isn't the core's own retro_load_game()
 * that has the content at hand, such as from a framework that wraps it. The data, when there is
 * any, is tried first, and copied. Unload it with libretro_physfs_unload_game().
 *
 * @param environ_cb The environment callback, as with libretro_physfs_load_game().
 * @param path The path of the content. NULL when there is only data.
 * @param data The data of the content, as the frontend loaded it. NULL when there is only a path.
 * @param size The size of the data.
 *
 * @return True when the content was mounted. False otherwise, which leaves things as they are
 *         after libretro_physfs_unload_game().
 *
 * @see libretro_physfs_load_game()
 * @see libretro_physfs_unload_game()
 */
LIBRETRO_PHYSFS_API bool libretro_physfs_load_content(retro_environment_t environ_cb, const char* path, const void* data, size_t size);

/**
 * Unmounts everything that libretro_physfs_load_game() mounted.
 *
 * PhysFS is deinitialized when it was libretro_physfs_load_game() that initialized it, and is
 * left with its other mounts otherwise.
 *
 * Call it from retro_unload_game(), once every file and directory is closed. PhysFS refuses to
 * unmount what still has a file open, so that is kept track of, for a later call to try again.
 *
 * @return True when everything was unmounted. False when something is still mounted, as a file
 *         in it is still open.
 *
 * @see libretro_physfs_load_game()
 */
LIBRETRO_PHYSFS_API bool libretro_physfs_unload_game(void);

/**
 * Gets the read-only libretro VFS interface whose calls are served by PhysFS.
 *
 * Paths are cleaned up before PhysFS sees them: back slashes become forward slashes, leading
 * and repeated slashes and "." are dropped, and ".." is resolved. A path that climbs above the
 * root, or is empty, is rejected. So "./hello.txt" is hello.txt at the root of the content.
 *
 * Files are opened with RETRO_VFS_FILE_ACCESS_READ only. Every call that would change
 * something fails with PHYSFS_ERR_READ_ONLY. When a call fails, PHYSFS_getLastErrorCode()
 * tells why.
 *
 * @return The interface, providing VFS API v1 to LIBRETRO_PHYSFS_VFS_VERSION. It is owned by
 *         libretro_physfs, lives for the whole program, and must not be modified.
 *
 * @see libretro_physfs_vfs_interface_info()
 */
LIBRETRO_PHYSFS_API struct retro_vfs_interface* libretro_physfs_vfs_interface(void);

/**
 * Answers a VFS interface request with the PhysFS interface.
 *
 * Behaves the way RETRO_ENVIRONMENT_GET_VFS_INTERFACE does, so the result can be passed to
 * libretro-common's filestream_vfs_init(), path_vfs_init() and dirent_vfs_init().
 *
 * @param info The request. On success, required_interface_version is set to
 *             LIBRETRO_PHYSFS_VFS_VERSION, and iface to the PhysFS interface. Untouched on failure.
 *
 * @return True when the interface was provided, false when info is NULL or asks for a newer
 *         VFS API version than LIBRETRO_PHYSFS_VFS_VERSION.
 *
 * @see libretro_physfs_vfs_interface()
 */
LIBRETRO_PHYSFS_API bool libretro_physfs_vfs_interface_info(struct retro_vfs_interface_info* info);

#ifdef __cplusplus
}
#endif

#endif  // LIBRETRO_PHYSFS_H_

#ifdef LIBRETRO_PHYSFS_IMPLEMENTATION
#ifndef LIBRETRO_PHYSFS_IMPLEMENTATION_ONCE
#define LIBRETRO_PHYSFS_IMPLEMENTATION_ONCE

#include <stdint.h> // int32_t, int64_t, uintptr_t, INT32_MAX
#include <string.h> // strlen, memcpy

#ifndef LIBRETRO_PHYSFS_PHYSFS_H
#define LIBRETRO_PHYSFS_PHYSFS_H "physfs.h"
#endif
#include LIBRETRO_PHYSFS_PHYSFS_H

#if !defined(LIBRETRO_PHYSFS_MALLOC) || !defined(LIBRETRO_PHYSFS_FREE)
    #include <stdlib.h> // malloc, free
#endif

#ifndef LIBRETRO_PHYSFS_MALLOC
    #define LIBRETRO_PHYSFS_MALLOC(size) malloc(size)
#endif

#ifndef LIBRETRO_PHYSFS_FREE
    #define LIBRETRO_PHYSFS_FREE(pointer) free(pointer)
#endif

// Where the directories of the frontend are mounted. NULL leaves one out.
#ifndef LIBRETRO_PHYSFS_SAVE_DIRECTORY
    #define LIBRETRO_PHYSFS_SAVE_DIRECTORY "saves"
#endif

#ifndef LIBRETRO_PHYSFS_SYSTEM_DIRECTORY
    #define LIBRETRO_PHYSFS_SYSTEM_DIRECTORY "system"
#endif

#ifndef LIBRETRO_PHYSFS_ASSETS_DIRECTORY
    #define LIBRETRO_PHYSFS_ASSETS_DIRECTORY "assets"
#endif

#ifndef LIBRETRO_PHYSFS_PLAYLIST_DIRECTORY
    #define LIBRETRO_PHYSFS_PLAYLIST_DIRECTORY "playlists"
#endif

#ifndef LIBRETRO_PHYSFS_CORE_DIRECTORY
    #define LIBRETRO_PHYSFS_CORE_DIRECTORY NULL
#endif

#ifdef __cplusplus
extern "C" {
#endif

/**
 * What a retro_vfs_file_handle from this interface points at.
 *
 * libretro leaves the handle structs for the VFS implementation to define. They get their own
 * names here, and are cast, so that they can't clash with another definition of them.
 */
typedef struct libretro_physfs_file {
    PHYSFS_File* handle;
    char* path; // The path as it was given to open(), stored right after this struct.
} libretro_physfs_file;

/**
 * Cleans up a VFS path into one that PhysFS accepts.
 *
 * PhysFS paths are relative to its root, use forward slashes, and are refused outright when
 * they have a "." or ".." element. VFS paths are encouraged to look like "./game.bin", so
 * those elements are resolved here.
 *
 * @return The path, to be freed with LIBRETRO_PHYSFS_FREE(), with "" being the root. NULL when
 *         the path is NULL, empty, or climbs above the root.
 */
static char* libretro_physfs_normalize(const char* path) {
    if (path == NULL || path[0] == '\0') {
        PHYSFS_setErrorCode(PHYSFS_ERR_INVALID_ARGUMENT);
        return NULL;
    }

    // Elements are only ever dropped, so the result never outgrows the given path.
    char* out = (char*)LIBRETRO_PHYSFS_MALLOC(strlen(path) + 1);
    if (out == NULL) {
        PHYSFS_setErrorCode(PHYSFS_ERR_OUT_OF_MEMORY);
        return NULL;
    }

    size_t length = 0;
    const char* cursor = path;
    for (;;) {
        while (*cursor == '/' || *cursor == '\\') {
            cursor++;
        }

        const char* element = cursor;
        while (*cursor != '\0' && *cursor != '/' && *cursor != '\\') {
            cursor++;
        }

        size_t elementLength = (size_t)(cursor - element);
        if (elementLength == 0) {
            break;
        }

        if (elementLength == 1 && element[0] == '.') {
            continue;
        }

        if (elementLength == 2 && element[0] == '.' && element[1] == '.') {
            // Nothing is left to step out of, so this would escape the PhysFS root.
            if (length == 0) {
                LIBRETRO_PHYSFS_FREE(out);
                PHYSFS_setErrorCode(PHYSFS_ERR_BAD_FILENAME);
                return NULL;
            }

            // Drop the last element, along with the slash in front of it.
            while (length > 0 && out[length - 1] != '/') {
                length--;
            }
            if (length > 0) {
                length--;
            }
            continue;
        }

        if (length > 0) {
            out[length++] = '/';
        }
        memcpy(out + length, element, elementLength);
        length += elementLength;
    }

    out[length] = '\0';
    return out;
}

/**
 * Fails a call that would change something, for the VFS calls that all do.
 */
static int libretro_physfs_read_only(void) {
    PHYSFS_setErrorCode(PHYSFS_ERR_READ_ONLY);
    return -1;
}

static const char* RETRO_CALLCONV libretro_physfs_vfs_get_path(struct retro_vfs_file_handle* stream) {
    libretro_physfs_file* file = (libretro_physfs_file*)stream;
    return file != NULL ? file->path : NULL;
}

static struct retro_vfs_file_handle* RETRO_CALLCONV libretro_physfs_vfs_open(const char* path, unsigned mode, unsigned hints) {
    (void)hints;

    if ((mode & RETRO_VFS_FILE_ACCESS_READ_WRITE) != RETRO_VFS_FILE_ACCESS_READ) {
        libretro_physfs_read_only();
        return NULL;
    }

    char* normalized = libretro_physfs_normalize(path);
    if (normalized == NULL) {
        return NULL;
    }

    // Look the file up ahead of opening it. Some platforms are happy to open a directory, and
    // only fail once it is read, and not all of them tell why a file can't be opened. A file
    // that isn't there leaves PHYSFS_ERR_NOT_FOUND behind.
    PHYSFS_Stat stat;
    PHYSFS_File* handle = NULL;
    if (PHYSFS_stat(normalized, &stat) != 0) {
        if (stat.filetype == PHYSFS_FILETYPE_DIRECTORY) {
            PHYSFS_setErrorCode(PHYSFS_ERR_NOT_A_FILE);
        }
        else {
            handle = PHYSFS_openRead(normalized);
        }
    }

    LIBRETRO_PHYSFS_FREE(normalized);
    if (handle == NULL) {
        return NULL;
    }

    size_t pathSize = strlen(path) + 1;
    libretro_physfs_file* file = (libretro_physfs_file*)LIBRETRO_PHYSFS_MALLOC(sizeof(libretro_physfs_file) + pathSize);
    if (file == NULL) {
        PHYSFS_close(handle);
        PHYSFS_setErrorCode(PHYSFS_ERR_OUT_OF_MEMORY);
        return NULL;
    }

    file->handle = handle;
    file->path = (char*)(file + 1);
    memcpy(file->path, path, pathSize);

    return (struct retro_vfs_file_handle*)file;
}

static int RETRO_CALLCONV libretro_physfs_vfs_close(struct retro_vfs_file_handle* stream) {
    libretro_physfs_file* file = (libretro_physfs_file*)stream;
    if (file == NULL) {
        return -1;
    }

    int result = PHYSFS_close(file->handle) != 0 ? 0 : -1;
    LIBRETRO_PHYSFS_FREE(file);
    return result;
}

static int64_t RETRO_CALLCONV libretro_physfs_vfs_size(struct retro_vfs_file_handle* stream) {
    libretro_physfs_file* file = (libretro_physfs_file*)stream;
    return file != NULL ? (int64_t)PHYSFS_fileLength(file->handle) : -1;
}

static int64_t RETRO_CALLCONV libretro_physfs_vfs_tell(struct retro_vfs_file_handle* stream) {
    libretro_physfs_file* file = (libretro_physfs_file*)stream;
    return file != NULL ? (int64_t)PHYSFS_tell(file->handle) : -1;
}

static int64_t RETRO_CALLCONV libretro_physfs_vfs_seek(struct retro_vfs_file_handle* stream, int64_t offset, int seek_position) {
    libretro_physfs_file* file = (libretro_physfs_file*)stream;
    if (file == NULL) {
        return -1;
    }

    int64_t base;
    switch (seek_position) {
        case RETRO_VFS_SEEK_POSITION_START:
            base = 0;
            break;
        case RETRO_VFS_SEEK_POSITION_CURRENT:
            base = (int64_t)PHYSFS_tell(file->handle);
            break;
        case RETRO_VFS_SEEK_POSITION_END:
            base = (int64_t)PHYSFS_fileLength(file->handle);
            break;
        default:
            PHYSFS_setErrorCode(PHYSFS_ERR_INVALID_ARGUMENT);
            return -1;
    }

    // The position or length is -1 when PhysFS can't tell it.
    if (base < 0) {
        return -1;
    }

    if (offset < -base || offset > INT64_MAX - base) {
        PHYSFS_setErrorCode(PHYSFS_ERR_INVALID_ARGUMENT);
        return -1;
    }

    return PHYSFS_seek(file->handle, (PHYSFS_uint64)(base + offset)) != 0 ? 0 : -1;
}

static int64_t RETRO_CALLCONV libretro_physfs_vfs_read(struct retro_vfs_file_handle* stream, void* s, uint64_t len) {
    libretro_physfs_file* file = (libretro_physfs_file*)stream;
    if (file == NULL || s == NULL) {
        return -1;
    }

    return (int64_t)PHYSFS_readBytes(file->handle, s, (PHYSFS_uint64)len);
}

static int64_t RETRO_CALLCONV libretro_physfs_vfs_write(struct retro_vfs_file_handle* stream, const void* s, uint64_t len) {
    (void)stream;
    (void)s;
    (void)len;
    return libretro_physfs_read_only();
}

static int RETRO_CALLCONV libretro_physfs_vfs_flush(struct retro_vfs_file_handle* stream) {
    // Nothing is ever written, so there is nothing to flush.
    return stream != NULL ? 0 : -1;
}

static int RETRO_CALLCONV libretro_physfs_vfs_remove(const char* path) {
    (void)path;
    return libretro_physfs_read_only();
}

static int RETRO_CALLCONV libretro_physfs_vfs_rename(const char* old_path, const char* new_path) {
    (void)old_path;
    (void)new_path;
    return libretro_physfs_read_only();
}

#if LIBRETRO_PHYSFS_VFS_VERSION >= 2
static int64_t RETRO_CALLCONV libretro_physfs_vfs_truncate(struct retro_vfs_file_handle* stream, int64_t length) {
    (void)stream;
    (void)length;
    return libretro_physfs_read_only();
}
#endif  // LIBRETRO_PHYSFS_VFS_VERSION >= 2

#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
/**
 * What a retro_vfs_dir_handle from this interface points at.
 */
typedef struct libretro_physfs_dir {
    char** entries; // From PHYSFS_enumerateFiles(), ending with a NULL.
    size_t next; // Index of the entry that readdir() looks at next.
    const char* current; // Name of the current entry, NULL before the first and after the last.
    bool includeHidden;
    char* path; // The normalized path of the directory, stored right after this struct.
} libretro_physfs_dir;

/**
 * Looks up a VFS path in PhysFS.
 *
 * @return True when it is there, with stat filled in.
 */
static bool libretro_physfs_stat(const char* path, PHYSFS_Stat* stat) {
    char* normalized = libretro_physfs_normalize(path);
    if (normalized == NULL) {
        return false;
    }

    int found = PHYSFS_stat(normalized, stat);
    LIBRETRO_PHYSFS_FREE(normalized);
    return found != 0;
}

/**
 * Turns what PhysFS knows of a file into RETRO_VFS_STAT flags, and its size.
 */
static int libretro_physfs_stat_flags(const PHYSFS_Stat* stat, int64_t* size) {
    // PhysFS reports -1 as the size of directories, and of what it can't tell the size of.
    if (size != NULL) {
        *size = stat->filesize > 0 ? (int64_t)stat->filesize : 0;
    }

    int flags = RETRO_VFS_STAT_IS_VALID;
    if (stat->filetype == PHYSFS_FILETYPE_DIRECTORY) {
        flags |= RETRO_VFS_STAT_IS_DIRECTORY;
    }
    return flags;
}

static int RETRO_CALLCONV libretro_physfs_vfs_stat(const char* path, int32_t* size) {
    PHYSFS_Stat stat;
    if (!libretro_physfs_stat(path, &stat)) {
        return 0;
    }

    // A size beyond what fits is reported as the largest that does, rather than wrapping.
    int64_t size64 = 0;
    int flags = libretro_physfs_stat_flags(&stat, &size64);
    if (size != NULL) {
        *size = size64 > INT32_MAX ? INT32_MAX : (int32_t)size64;
    }

    return flags;
}

#if LIBRETRO_PHYSFS_VFS_VERSION >= 4
static int RETRO_CALLCONV libretro_physfs_vfs_stat_64(const char* path, int64_t* size) {
    PHYSFS_Stat stat;
    if (!libretro_physfs_stat(path, &stat)) {
        return 0;
    }

    return libretro_physfs_stat_flags(&stat, size);
}
#endif  // LIBRETRO_PHYSFS_VFS_VERSION >= 4

static int RETRO_CALLCONV libretro_physfs_vfs_mkdir(const char* dir) {
    (void)dir;
    return libretro_physfs_read_only();
}

static struct retro_vfs_dir_handle* RETRO_CALLCONV libretro_physfs_vfs_opendir(const char* dir, bool include_hidden) {
    char* normalized = libretro_physfs_normalize(dir);
    if (normalized == NULL) {
        return NULL;
    }

    // PhysFS lists a missing directory, or a file, as an empty directory.
    PHYSFS_Stat stat;
    size_t pathSize = strlen(normalized) + 1;
    libretro_physfs_dir* handle = NULL;
    if (PHYSFS_stat(normalized, &stat) != 0 && stat.filetype == PHYSFS_FILETYPE_DIRECTORY) {
        handle = (libretro_physfs_dir*)LIBRETRO_PHYSFS_MALLOC(sizeof(libretro_physfs_dir) + pathSize);
    }

    if (handle != NULL) {
        handle->entries = PHYSFS_enumerateFiles(normalized);
        handle->next = 0;
        handle->current = NULL;
        handle->includeHidden = include_hidden;
        handle->path = (char*)(handle + 1);
        memcpy(handle->path, normalized, pathSize);

        if (handle->entries == NULL) {
            LIBRETRO_PHYSFS_FREE(handle);
            handle = NULL;
        }
    }

    LIBRETRO_PHYSFS_FREE(normalized);
    return (struct retro_vfs_dir_handle*)handle;
}

static bool RETRO_CALLCONV libretro_physfs_vfs_readdir(struct retro_vfs_dir_handle* dirstream) {
    libretro_physfs_dir* dir = (libretro_physfs_dir*)dirstream;
    if (dir == NULL) {
        return false;
    }

    // PhysFS has no notion of hidden files, so follow the leading dot convention.
    do {
        dir->current = dir->entries[dir->next];
        if (dir->current != NULL) {
            dir->next++;
        }
    } while (dir->current != NULL && !dir->includeHidden && dir->current[0] == '.');

    return dir->current != NULL;
}

static const char* RETRO_CALLCONV libretro_physfs_vfs_dirent_get_name(struct retro_vfs_dir_handle* dirstream) {
    libretro_physfs_dir* dir = (libretro_physfs_dir*)dirstream;
    return dir != NULL ? dir->current : NULL;
}

/**
 * Looks up the current entry of a directory in PhysFS.
 *
 * @return True when there is a current entry, with stat filled in.
 */
static bool libretro_physfs_dirent(struct retro_vfs_dir_handle* dirstream, PHYSFS_Stat* stat) {
    libretro_physfs_dir* dir = (libretro_physfs_dir*)dirstream;
    if (dir == NULL || dir->current == NULL) {
        return false;
    }

    size_t pathLength = strlen(dir->path);
    size_t nameSize = strlen(dir->current) + 1;
    char* path = (char*)LIBRETRO_PHYSFS_MALLOC(pathLength + 1 + nameSize);
    if (path == NULL) {
        return false;
    }

    // The path of the directory is normalized already, where "" is the root.
    memcpy(path, dir->path, pathLength);
    path[pathLength] = '/';
    memcpy(path + pathLength + 1, dir->current, nameSize);

    int found = PHYSFS_stat(path, stat);
    LIBRETRO_PHYSFS_FREE(path);
    return found != 0;
}

static bool RETRO_CALLCONV libretro_physfs_vfs_dirent_is_dir(struct retro_vfs_dir_handle* dirstream) {
    PHYSFS_Stat stat;
    return libretro_physfs_dirent(dirstream, &stat) && stat.filetype == PHYSFS_FILETYPE_DIRECTORY;
}

static int RETRO_CALLCONV libretro_physfs_vfs_closedir(struct retro_vfs_dir_handle* dirstream) {
    libretro_physfs_dir* dir = (libretro_physfs_dir*)dirstream;
    if (dir == NULL) {
        return -1;
    }

    PHYSFS_freeList(dir->entries);
    LIBRETRO_PHYSFS_FREE(dir);
    return 0;
}
#endif  // LIBRETRO_PHYSFS_VFS_VERSION >= 3

LIBRETRO_PHYSFS_API struct retro_vfs_interface* libretro_physfs_vfs_interface(void) {
    // Static, so any field that a newer libretro.h adds beyond LIBRETRO_PHYSFS_VFS_VERSION is
    // NULL. It is filled in here rather than with an initializer, as that would have to name
    // every one of those fields. Each call stores the same values, so calling this from more
    // than one thread is harmless.
    static struct retro_vfs_interface vfs;

    vfs.get_path = libretro_physfs_vfs_get_path;
    vfs.open = libretro_physfs_vfs_open;
    vfs.close = libretro_physfs_vfs_close;
    vfs.size = libretro_physfs_vfs_size;
    vfs.tell = libretro_physfs_vfs_tell;
    vfs.seek = libretro_physfs_vfs_seek;
    vfs.read = libretro_physfs_vfs_read;
    vfs.write = libretro_physfs_vfs_write;
    vfs.flush = libretro_physfs_vfs_flush;
    vfs.remove = libretro_physfs_vfs_remove;
    vfs.rename = libretro_physfs_vfs_rename;
#if LIBRETRO_PHYSFS_VFS_VERSION >= 2
    vfs.truncate = libretro_physfs_vfs_truncate;
#endif
#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
    vfs.stat = libretro_physfs_vfs_stat;
    vfs.mkdir = libretro_physfs_vfs_mkdir;
    vfs.opendir = libretro_physfs_vfs_opendir;
    vfs.readdir = libretro_physfs_vfs_readdir;
    vfs.dirent_get_name = libretro_physfs_vfs_dirent_get_name;
    vfs.dirent_is_dir = libretro_physfs_vfs_dirent_is_dir;
    vfs.closedir = libretro_physfs_vfs_closedir;
#endif
#if LIBRETRO_PHYSFS_VFS_VERSION >= 4
    vfs.stat_64 = libretro_physfs_vfs_stat_64;
#endif

    return &vfs;
}

LIBRETRO_PHYSFS_API bool libretro_physfs_vfs_interface_info(struct retro_vfs_interface_info* info) {
    if (info == NULL || info->required_interface_version > LIBRETRO_PHYSFS_VFS_VERSION) {
        return false;
    }

    info->required_interface_version = LIBRETRO_PHYSFS_VFS_VERSION;
    info->iface = libretro_physfs_vfs_interface();
    return true;
}

/**
 * Something that libretro_physfs_load_game() mounted, for libretro_physfs_unload_game() to
 * unmount.
 */
typedef struct libretro_physfs_mounted {
    struct libretro_physfs_mounted* next;
    char* name; // What PhysFS knows the mount by, stored right after this struct.
} libretro_physfs_mounted;

static libretro_physfs_mounted* libretro_physfs_mounts;

// Whether PhysFS was initialized by libretro_physfs_load_game(), which makes it this library's
// to deinitialize.
static bool libretro_physfs_initialized;

/**
 * Frees the copy of the content's data, once PhysFS unmounts it.
 */
static void libretro_physfs_free_data(void* data) {
    LIBRETRO_PHYSFS_FREE(data);
}

/**
 * Mounts a path into the PhysFS tree, or data when there is any, and keeps track of it.
 *
 * @param name The path to mount, or the name that the data goes by.
 * @param mountPoint Where in the PhysFS tree to mount it. NULL is the root.
 * @param data The data of an archive to mount instead of the path. NULL to mount the path.
 * @param del What PhysFS frees the data with when it unmounts it. NULL to leave it be.
 */
static bool libretro_physfs_mount(const char* name, const char* mountPoint, const void* data, size_t size, void (*del)(void*)) {
    // What is mounted already wasn't mounted here, so it is not for unloading to unmount.
    // PhysFS reports it as mounted without looking at it, which would leave data with no owner.
    if (PHYSFS_getMountPoint(name) != NULL) {
        return data == NULL;
    }

    size_t nameSize = strlen(name) + 1;
    libretro_physfs_mounted* mounted = (libretro_physfs_mounted*)LIBRETRO_PHYSFS_MALLOC(sizeof(libretro_physfs_mounted) + nameSize);
    if (mounted == NULL) {
        return false;
    }

    int result = data != NULL
        ? PHYSFS_mountMemory(data, (PHYSFS_uint64)size, del, name, mountPoint, 1)
        : PHYSFS_mount(name, mountPoint, 1);
    if (result == 0) {
        LIBRETRO_PHYSFS_FREE(mounted);
        return false;
    }

    mounted->name = (char*)(mounted + 1);
    memcpy(mounted->name, name, nameSize);
    mounted->next = libretro_physfs_mounts;
    libretro_physfs_mounts = mounted;
    return true;
}

/**
 * Mounts the data of an archive as the root of the PhysFS tree.
 *
 * @param persistent Whether the frontend keeps the data around until the content is unloaded.
 */
static bool libretro_physfs_mount_data(const void* data, size_t size, const char* name, bool persistent) {
    // Data that is kept around is read from where it is.
    if (persistent) {
        return libretro_physfs_mount(name, NULL, data, size, NULL);
    }

    // Have PhysFS look at the data as it is first, so that data that isn't an archive, however
    // large, never gets copied.
    if (PHYSFS_getMountPoint(name) != NULL || PHYSFS_mountMemory(data, (PHYSFS_uint64)size, NULL, name, NULL, 1) == 0) {
        return false;
    }
    PHYSFS_unmount(name);

    // The frontend only keeps the data around until retro_load_game() returns, and PhysFS
    // reads from it for as long as it is mounted, so mount a copy of it.
    void* copy = LIBRETRO_PHYSFS_MALLOC(size);
    if (copy == NULL) {
        return false;
    }

    // PhysFS only takes ownership of the copy once it is mounted.
    memcpy(copy, data, size);
    if (!libretro_physfs_mount(name, NULL, copy, size, libretro_physfs_free_data)) {
        LIBRETRO_PHYSFS_FREE(copy);
        return false;
    }

    return true;
}

/**
 * Gets the directory that a file is in.
 *
 * @param name Set to where the name of the file starts in the path.
 *
 * @return The directory, to be freed with LIBRETRO_PHYSFS_FREE(). NULL when out of memory.
 */
static char* libretro_physfs_directory_of(const char* path, const char** name) {
    // Find where the name of the file starts, which is after the last slash of either kind.
    *name = path;
    for (const char* cursor = path; *cursor != '\0'; cursor++) {
        if (*cursor == '/' || *cursor == '\\') {
            *name = cursor + 1;
        }
    }

    // The directory keeps its trailing slash, which is all there is to the root directory.
    // A path without a directory is in the current one.
    size_t length = (size_t)(*name - path);
    char* directory = (char*)LIBRETRO_PHYSFS_MALLOC(length + 2);
    if (directory == NULL) {
        return NULL;
    }

    memcpy(directory, path, length);
    directory[length] = '\0';
    if (length == 0) {
        directory[0] = '.';
        directory[1] = '\0';
    }

    return directory;
}

/**
 * Mounts the directory that a file is in as the root of the PhysFS tree.
 */
static bool libretro_physfs_mount_directory_of(const char* path) {
    const char* name;
    char* directory = libretro_physfs_directory_of(path, &name);
    if (directory == NULL) {
        return false;
    }

    // The directory of a file that isn't there may well be, which doesn't make it the content.
    // It stays mounted for a failed load to unmount, along with the rest.
    bool mounted = libretro_physfs_mount(directory, NULL, NULL, 0, NULL) && PHYSFS_exists(name) != 0;
    LIBRETRO_PHYSFS_FREE(directory);
    return mounted;
}

/**
 * Asks the frontend whether it gave the data of the content, which it does unless the core asks
 * for the full path, by its retro_get_system_info() or an override of it for the extension.
 *
 * @param persistentData Set to whether the frontend keeps the data around until the content is
 *                       unloaded, rather than only until retro_load_game() returns.
 *
 * @return True when the frontend told, with needFullpath and persistentData set. False when it
 *         can't tell.
 */
static bool libretro_physfs_need_fullpath(retro_environment_t environ_cb, const struct retro_game_info* game, bool* needFullpath, bool* persistentData) {
#ifdef RETRO_ENVIRONMENT_GET_GAME_INFO_EXT
    const struct retro_game_info_ext* ext = NULL;
    if (environ_cb == NULL || !environ_cb(RETRO_ENVIRONMENT_GET_GAME_INFO_EXT, &ext) || ext == NULL) {
        return false;
    }

    // From retro_load_game_special(), it is the first of the contents, which may not be this
    // one. Its data is the same as what was given, or its path when there is no data.
    if (ext->data != NULL ? ext->data == game->data : (ext->full_path != NULL && game->path != NULL && strcmp(ext->full_path, game->path) == 0)) {
        *needFullpath = ext->data == NULL;
        *persistentData = ext->data != NULL && ext->persistent_data;
        return true;
    }
#else
    (void)environ_cb;
    (void)game;
    (void)needFullpath;
    (void)persistentData;
#endif
    return false;
}

/**
 * Mounts content as the root of the PhysFS tree, along with the directories of the frontend.
 *
 * @param data The data of the content, NULL to only mount the path.
 * @param persistent Whether the frontend keeps the data around until the content is unloaded.
 */
static bool libretro_physfs_load(retro_environment_t environ_cb, const char* path, const void* data, size_t size, bool persistent) {
    bool hasPath = path != NULL && path[0] != '\0';
    bool hasData = data != NULL && size > 0;
    if (!hasPath && !hasData) {
        return false;
    }

    // PhysFS that is built for its libretro platform, which reads through the VFS of the
    // frontend, takes the environment callback in place of the path of the program. It refuses
    // to start without one, which is how it is told apart from PhysFS for any other platform.
    // The callback goes through an integer, as a function is not to be cast to a pointer to data.
    if (PHYSFS_isInit() == 0) {
        if (PHYSFS_init(NULL) == 0 && (environ_cb == NULL || PHYSFS_init((const char*)(uintptr_t)environ_cb) == 0)) {
            return false;
        }
        libretro_physfs_initialized = true;
    }

    // The data may be an archive, which goes by the path for PhysFS to tell what kind of
    // archive it is. PhysFS mounts archives and directories from the path. What is left is a
    // file that isn't an archive.
    if (!(hasData && libretro_physfs_mount_data(data, size, hasPath ? path : "content", persistent))
            && !(hasPath && libretro_physfs_mount(path, NULL, NULL, 0, NULL))
            && !(hasPath && libretro_physfs_mount_directory_of(path))) {
        libretro_physfs_unload_game();
        return false;
    }

    // The directories of the frontend each get a directory of their own next to the content.
    // They are appended, so the content comes first where it has a directory of the same name.
    // A frontend doesn't have to have any of them, so one that is missing is left out, as is one
    // without a mount point. The path of the core is a file, so it is the directory it is in.
    static const struct {
        unsigned command;
        const char* mountPoint;
        bool isFile;
    } directories[] = {
        { RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, LIBRETRO_PHYSFS_SAVE_DIRECTORY, false },
        { RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, LIBRETRO_PHYSFS_SYSTEM_DIRECTORY, false },
        { RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY, LIBRETRO_PHYSFS_ASSETS_DIRECTORY, false },
#ifdef RETRO_ENVIRONMENT_GET_PLAYLIST_DIRECTORY
        { RETRO_ENVIRONMENT_GET_PLAYLIST_DIRECTORY, LIBRETRO_PHYSFS_PLAYLIST_DIRECTORY, false },
#endif
        { RETRO_ENVIRONMENT_GET_LIBRETRO_PATH, LIBRETRO_PHYSFS_CORE_DIRECTORY, true },
    };

    for (size_t i = 0; environ_cb != NULL && i < sizeof(directories) / sizeof(directories[0]); i++) {
        const char* directory = NULL;
        if (directories[i].mountPoint == NULL || !environ_cb(directories[i].command, &directory) || directory == NULL || directory[0] == '\0') {
            continue;
        }

        if (!directories[i].isFile) {
            libretro_physfs_mount(directory, directories[i].mountPoint, NULL, 0, NULL);
            continue;
        }

        const char* name;
        char* parent = libretro_physfs_directory_of(directory, &name);
        if (parent != NULL) {
            libretro_physfs_mount(parent, directories[i].mountPoint, NULL, 0, NULL);
            LIBRETRO_PHYSFS_FREE(parent);
        }
    }

    return true;
}

LIBRETRO_PHYSFS_API bool libretro_physfs_load_game(retro_environment_t environ_cb, const struct retro_game_info* game) {
    if (game == NULL) {
        return false;
    }

    // The frontend only gives data when the core doesn't ask for the full path, and is free to
    // leave anything at all in its place when it does. When the frontend can't tell which, the
    // core is the one that knows.
    bool needFullpath;
    bool persistentData = false;
    if (!libretro_physfs_need_fullpath(environ_cb, game, &needFullpath, &persistentData)) {
        struct retro_system_info system;
        memset(&system, 0, sizeof(system));
        retro_get_system_info(&system);
        needFullpath = system.need_fullpath;
    }

    return libretro_physfs_load(environ_cb, game->path, needFullpath ? NULL : game->data, game->size, persistentData);
}

LIBRETRO_PHYSFS_API bool libretro_physfs_load_content(retro_environment_t environ_cb, const char* path, const void* data, size_t size) {
    return libretro_physfs_load(environ_cb, path, data, size, false);
}

LIBRETRO_PHYSFS_API bool libretro_physfs_unload_game(void) {
    // PhysFS refuses to unmount what still has a file open, which is kept for a later call to
    // try again. Everything is gone already when PhysFS was deinitialized by someone else.
    libretro_physfs_mounted** link = &libretro_physfs_mounts;
    while (*link != NULL) {
        libretro_physfs_mounted* mounted = *link;
        if (PHYSFS_isInit() != 0 && PHYSFS_unmount(mounted->name) == 0) {
            link = &mounted->next;
            continue;
        }

        *link = mounted->next;
        LIBRETRO_PHYSFS_FREE(mounted);
    }

    // PhysFS is deinitialized once nothing is left, when it is this library's to deinitialize.
    if (libretro_physfs_initialized && libretro_physfs_mounts == NULL && (PHYSFS_isInit() == 0 || PHYSFS_deinit() != 0)) {
        libretro_physfs_initialized = false;
    }

    return libretro_physfs_mounts == NULL && !libretro_physfs_initialized;
}

#ifdef __cplusplus
}
#endif

#endif  // LIBRETRO_PHYSFS_IMPLEMENTATION_ONCE
#endif  // LIBRETRO_PHYSFS_IMPLEMENTATION
