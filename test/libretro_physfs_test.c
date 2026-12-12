#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "physfs.h"

// The VFS of a frontend, from libretro-common.
#include <vfs/vfs_implementation.h>

#define LIBRETRO_PHYSFS_IMPLEMENTATION
#include "../libretro_physfs.h"

// Unlike assert(), runs the check in every build type, including NDEBUG.
#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#define HELLO "Hello from PhysFS!\n"

// What the root of an archive has, along with the directories of the frontend, as mounted by
// default, or at the mount points that the test is built with.
#ifdef LIBRETRO_PHYSFS_TEST_MOUNT_POINTS
    #define ROOT_WITH_DIRECTORIES "hello.txt\nlibretro/\nsub/\n"
#else
    #define ROOT_WITH_DIRECTORIES "hello.txt\nsaves/\nsub/\n"
#endif
#define HELLO_SIZE ((int64_t)(sizeof(HELLO) - 1))

/**
 * The environment callback of a frontend. PhysFS is built for its libretro platform, which
 * reads everything through the VFS that this hands out. It has none of the directories.
 */
static bool RETRO_CALLCONV environment(unsigned cmd, void* data) {
    static struct retro_vfs_interface vfs;
    vfs.get_path = retro_vfs_file_get_path_impl;
    vfs.open = retro_vfs_file_open_impl;
    vfs.close = retro_vfs_file_close_impl;
    vfs.size = retro_vfs_file_size_impl;
    vfs.tell = retro_vfs_file_tell_impl;
    vfs.seek = retro_vfs_file_seek_impl;
    vfs.read = retro_vfs_file_read_impl;
    vfs.write = retro_vfs_file_write_impl;
    vfs.flush = retro_vfs_file_flush_impl;
    vfs.remove = retro_vfs_file_remove_impl;
    vfs.rename = retro_vfs_file_rename_impl;
    vfs.truncate = retro_vfs_file_truncate_impl;
    vfs.stat = retro_vfs_stat_impl;
    vfs.mkdir = retro_vfs_mkdir_impl;
    vfs.opendir = retro_vfs_opendir_impl;
    vfs.readdir = retro_vfs_readdir_impl;
    vfs.dirent_get_name = retro_vfs_dirent_get_name_impl;
    vfs.dirent_is_dir = retro_vfs_dirent_is_dir_impl;
    vfs.closedir = retro_vfs_closedir_impl;

    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_VFS_INTERFACE: {
            struct retro_vfs_interface_info* info = (struct retro_vfs_interface_info*)data;
            if (info->required_interface_version > 3) {
                return false;
            }
            info->required_interface_version = 3;
            info->iface = &vfs;
            return true;
        }
        default:
            return false;
    }
}

/**
 * The environment callback of a frontend that answers for its save directory, with none.
 */
static bool RETRO_CALLCONV environment_with_null_directory(unsigned cmd, void* data) {
    if (cmd == RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY) {
        *(const char**)data = NULL;
        return true;
    }

    return environment(cmd, data);
}

/**
 * The environment callback of a frontend that has directories. Its save directory is there,
 * its system directory isn't, and it has no core assets or playlist directory. The core is in
 * resources/sub.
 */
static bool RETRO_CALLCONV environment_with_directories(unsigned cmd, void* data) {
    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            *(const char**)data = "resources/sub";
            return true;
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            *(const char**)data = "resources/missing";
            return true;
        case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY:
            *(const char**)data = NULL;
            return true;
        case RETRO_ENVIRONMENT_GET_LIBRETRO_PATH:
            *(const char**)data = "resources/sub/core_libretro.so";
            return true;
        default:
            return environment(cmd, data);
    }
}

/**
 * The extended information of the content that the frontend has, as given by the environment
 * callback below. NULL for a frontend that has none.
 */
static struct retro_game_info_ext* game_info_ext = NULL;

static bool RETRO_CALLCONV environment_with_game_info_ext(unsigned cmd, void* data) {
    if (cmd == RETRO_ENVIRONMENT_GET_GAME_INFO_EXT) {
        *(const struct retro_game_info_ext**)data = game_info_ext;
        return game_info_ext != NULL;
    }

    return environment(cmd, data);
}

/**
 * The core's side of the libretro API, which is asked whether the frontend was to give the
 * path of the content, or its data.
 */
static bool need_fullpath = true;

RETRO_API void retro_get_system_info(struct retro_system_info* info) {
    memset(info, 0, sizeof(*info));
    info->need_fullpath = need_fullpath;
}

/**
 * Loads content the way retro_load_game() would be given it.
 */
static bool load_game(retro_environment_t environ_cb, const char* path) {
    struct retro_game_info game;
    memset(&game, 0, sizeof(game));
    game.path = path;
    return libretro_physfs_load_game(environ_cb, &game);
}

/**
 * Checks that the whole of a file is the given text, reading it through the VFS interface.
 */
static void check_file(struct retro_vfs_interface* vfs, const char* path, const char* text) {
    char buffer[256];
    struct retro_vfs_file_handle* file = vfs->open(path, RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
    if (file == NULL) {
        fprintf(stderr, "Failed to open %s: %s\n", path, PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
    }
    CHECK(file != NULL);
    CHECK(vfs->size(file) == (int64_t)strlen(text));
    CHECK(vfs->read(file, buffer, sizeof(buffer)) == (int64_t)strlen(text));
    CHECK(memcmp(buffer, text, strlen(text)) == 0);
    CHECK(vfs->close(file) == 0);
}

static void test_interface_info(void) {
    CHECK(libretro_physfs_vfs_interface_info(NULL) == false);

    // A newer VFS API than is provided is refused, leaving the request as it was.
    struct retro_vfs_interface_info info;
    info.required_interface_version = LIBRETRO_PHYSFS_VFS_VERSION + 1;
    info.iface = NULL;
    CHECK(libretro_physfs_vfs_interface_info(&info) == false);
    CHECK(info.required_interface_version == LIBRETRO_PHYSFS_VFS_VERSION + 1);
    CHECK(info.iface == NULL);

    // An older one is answered with the version that is provided.
    info.required_interface_version = 1;
    CHECK(libretro_physfs_vfs_interface_info(&info) == true);
    CHECK(info.required_interface_version == LIBRETRO_PHYSFS_VFS_VERSION);
    CHECK(info.iface == libretro_physfs_vfs_interface());

    // Every call of the provided version is there.
    struct retro_vfs_interface* vfs = info.iface;
    CHECK(vfs->get_path != NULL);
    CHECK(vfs->open != NULL);
    CHECK(vfs->close != NULL);
    CHECK(vfs->size != NULL);
    CHECK(vfs->tell != NULL);
    CHECK(vfs->seek != NULL);
    CHECK(vfs->read != NULL);
    CHECK(vfs->write != NULL);
    CHECK(vfs->flush != NULL);
    CHECK(vfs->remove != NULL);
    CHECK(vfs->rename != NULL);
#if LIBRETRO_PHYSFS_VFS_VERSION >= 2
    CHECK(vfs->truncate != NULL);
#else
    CHECK(vfs->truncate == NULL);
#endif
#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
    CHECK(vfs->stat != NULL);
    CHECK(vfs->mkdir != NULL);
    CHECK(vfs->opendir != NULL);
    CHECK(vfs->readdir != NULL);
    CHECK(vfs->dirent_get_name != NULL);
    CHECK(vfs->dirent_is_dir != NULL);
    CHECK(vfs->closedir != NULL);
#else
    CHECK(vfs->stat == NULL);
#endif
#if LIBRETRO_PHYSFS_VFS_VERSION >= 4
    CHECK(vfs->stat_64 != NULL);
#else
    CHECK(vfs->stat_64 == NULL);
#endif

    // Anything newer than what is provided is left out, rather than pointing somewhere.
    CHECK(vfs->copy_begin == NULL);
    CHECK(vfs->read_at == NULL);
    CHECK(vfs->write_at == NULL);
}

#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
/**
 * Checks what is in a directory, as its entries in the order PhysFS sorts them, one per line,
 * with a slash after the directories.
 */
static void check_directory(struct retro_vfs_interface* vfs, const char* path, bool include_hidden, const char* expected) {
    char entries[256] = "";

    struct retro_vfs_dir_handle* dir = vfs->opendir(path, include_hidden);
    CHECK(dir != NULL);

    // There is no entry until the first one is read.
    CHECK(vfs->dirent_get_name(dir) == NULL);
    CHECK(vfs->dirent_is_dir(dir) == false);

    while (vfs->readdir(dir)) {
        const char* name = vfs->dirent_get_name(dir);
        CHECK(name != NULL);
        bool isDir = vfs->dirent_is_dir(dir);
        strcat(entries, name);
        strcat(entries, isDir ? "/\n" : "\n");

    }

    // There is no entry once the last one was read, and it stays that way.
    CHECK(vfs->dirent_get_name(dir) == NULL);
    CHECK(vfs->dirent_is_dir(dir) == false);
    CHECK(vfs->readdir(dir) == false);
    CHECK(vfs->closedir(dir) == 0);

    if (strcmp(entries, expected) != 0) {
        fprintf(stderr, "%s has:\n%s", path, entries);
    }
    CHECK(strcmp(entries, expected) == 0);
}
#endif  // LIBRETRO_PHYSFS_VFS_VERSION >= 3

static void test_load_game(struct retro_vfs_interface* vfs) {
    // Without content, there is nothing to mount.
    CHECK(libretro_physfs_load_game(environment, NULL) == false);
    CHECK(load_game(environment, NULL) == false);
    CHECK(load_game(environment, "") == false);

    // Content that isn't there fails to load, whether or not the directory it would be in is.
    CHECK(load_game(environment, "resources/missing.zip") == false);
    CHECK(load_game(environment, "missing/missing.zip") == false);
    CHECK(load_game(environment, "missing.zip") == false);

    // A failed load leaves nothing behind.
    CHECK(PHYSFS_isInit() == 0);

    // An archive is mounted.
    CHECK(load_game(environment, "resources/resources.zip") == true);
    CHECK(PHYSFS_isInit() != 0);
    check_file(vfs, "./hello.txt", HELLO);
    check_file(vfs, "./sub/nested.txt", "nested\n");

    // Unloading deinitializes PhysFS, which unmounts it.
    libretro_physfs_unload_game();
    CHECK(PHYSFS_isInit() == 0);

    // A frontend doesn't have to have a save directory, however it says so.
    CHECK(load_game(environment_with_null_directory, "resources/resources.zip") == true);
    check_file(vfs, "./hello.txt", HELLO);
    CHECK(PHYSFS_exists(LIBRETRO_PHYSFS_SAVE_DIRECTORY) == 0);
    libretro_physfs_unload_game();

    // PhysFS for libretro doesn't start without an environment callback.
    CHECK(load_game(NULL, "resources/resources.zip") == false);
    CHECK(PHYSFS_isInit() == 0);

    // A directory is mounted.
    CHECK(load_game(environment, "resources") == true);
    check_file(vfs, "./hello.txt", HELLO);
    check_file(vfs, "./sub/nested.txt", "nested\n");
    libretro_physfs_unload_game();
    CHECK(load_game(environment, "resources/sub/") == true);
    check_file(vfs, "./nested.txt", "nested\n");
    libretro_physfs_unload_game();

    // A file that isn't an archive has the directory that it is in mounted.
    CHECK(load_game(environment, "resources/sub/nested.txt") == true);
    check_file(vfs, "./nested.txt", "nested\n");
    CHECK(vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    libretro_physfs_unload_game();

    // A file without a directory is in the current one.
    CHECK(load_game(environment, "hello.txt") == true);
    check_file(vfs, "./hello.txt", HELLO);
    check_file(vfs, "./resources/sub/nested.txt", "nested\n");
    libretro_physfs_unload_game();

    // The directories that the frontend has are mounted next to the content.
    CHECK(load_game(environment_with_directories, "resources/resources.zip") == true);
    check_file(vfs, "./hello.txt", HELLO);
    check_file(vfs, "./sub/nested.txt", "nested\n");
    check_file(vfs, "./" LIBRETRO_PHYSFS_SAVE_DIRECTORY "/nested.txt", "nested\n");
#ifdef LIBRETRO_PHYSFS_TEST_MOUNT_POINTS
    check_file(vfs, "./" LIBRETRO_PHYSFS_CORE_DIRECTORY "/nested.txt", "nested\n");
#endif
#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
    check_directory(vfs, "/", false, ROOT_WITH_DIRECTORIES);
    check_directory(vfs, "./" LIBRETRO_PHYSFS_SAVE_DIRECTORY, false, "nested.txt\n");
#endif
    libretro_physfs_unload_game();

    // The same goes for content that is a file, next to the directory that it is in.
    CHECK(load_game(environment_with_directories, "resources/hello.txt") == true);
    check_file(vfs, "./" LIBRETRO_PHYSFS_SAVE_DIRECTORY "/nested.txt", "nested\n");
    check_file(vfs, "./sub/nested.txt", "nested\n");
    libretro_physfs_unload_game();

    // A core that asks for the full path is given no data, and whatever is in its place is
    // left alone.
    struct retro_game_info untouched;
    memset(&untouched, 0, sizeof(untouched));
    untouched.path = "resources/resources.zip";
    untouched.data = (const void*)(size_t)1;
    untouched.size = 1024;
    CHECK(libretro_physfs_load_game(environment, &untouched) == true);
    check_file(vfs, "./hello.txt", HELLO);
    libretro_physfs_unload_game();
    untouched.path = NULL;
    CHECK(libretro_physfs_load_game(environment, &untouched) == false);
    need_fullpath = false;

    // The data of an archive is mounted, with or without a path. The frontend only
    // keeps the data until the load is done, so it is gone by the time it is read from.
    FILE* archive = fopen("resources/resources.zip", "rb");
    CHECK(archive != NULL);
    char* data = (char*)malloc(65536);
    CHECK(data != NULL);
    struct retro_game_info game;
    memset(&game, 0, sizeof(game));
    game.size = fread(data, 1, 65536, archive);
    game.data = data;
    fclose(archive);
    CHECK(game.size > 0);
    CHECK(libretro_physfs_load_game(environment, &game) == true);
    memset(data, 0, game.size);
    check_file(vfs, "./hello.txt", HELLO);
    check_file(vfs, "./sub/nested.txt", "nested\n");
    libretro_physfs_unload_game();

    // The data comes first, whether or not the path could be mounted too.
    archive = fopen("resources/resources.zip", "rb");
    CHECK(fread(data, 1, 65536, archive) == game.size);
    fclose(archive);
    game.path = "missing/missing.zip";
    CHECK(libretro_physfs_load_game(environment, &game) == true);
    check_file(vfs, "./hello.txt", HELLO);
    libretro_physfs_unload_game();
    game.path = "resources/sub";
    CHECK(libretro_physfs_load_game(environment, &game) == true);
    check_file(vfs, "./hello.txt", HELLO);
    CHECK(vfs->open("./nested.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    libretro_physfs_unload_game();

    // Data that isn't an archive is not mounted, which leaves the path, and the directory of it.
    memset(data, 'x', game.size);
    game.path = NULL;
    CHECK(libretro_physfs_load_game(environment, &game) == false);
    CHECK(PHYSFS_isInit() == 0);
    game.path = "resources/resources.zip";
    CHECK(libretro_physfs_load_game(environment, &game) == true);
    check_file(vfs, "./sub/nested.txt", "nested\n");
    libretro_physfs_unload_game();
    game.path = "resources/hello.txt";
    CHECK(libretro_physfs_load_game(environment, &game) == true);
    check_file(vfs, "./sub/nested.txt", "nested\n");
    libretro_physfs_unload_game();

    // A frontend with extended information tells whether it gave the data, which a content
    // info override may have it do or not, whatever retro_get_system_info() says.
    struct retro_game_info_ext ext;
    memset(&ext, 0, sizeof(ext));
    game_info_ext = &ext;
    archive = fopen("resources/resources.zip", "rb");
    CHECK(fread(data, 1, 65536, archive) == game.size);
    fclose(archive);
    ext.data = data;
    ext.size = game.size;
    game.path = NULL;
    need_fullpath = true;
    CHECK(libretro_physfs_load_game(environment_with_game_info_ext, &game) == true);
    check_file(vfs, "./hello.txt", HELLO);
    libretro_physfs_unload_game();

    // Data that the frontend keeps around is read from where it is, rather than copied, so
    // clearing it clears the archive.
    ext.persistent_data = true;
    CHECK(libretro_physfs_load_game(environment_with_game_info_ext, &game) == true);
    check_file(vfs, "./hello.txt", HELLO);
    memset(data, 0, game.size);
    CHECK(vfs->open("./sub/nested.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    libretro_physfs_unload_game();
    ext.persistent_data = false;
    archive = fopen("resources/resources.zip", "rb");
    CHECK(fread(data, 1, 65536, archive) == game.size);
    fclose(archive);

    // Without the data, whatever is in its place is left alone.
    ext.data = NULL;
    ext.size = 0;
    ext.full_path = "resources/resources.zip";
    untouched.path = "resources/resources.zip";
    need_fullpath = false;
    CHECK(libretro_physfs_load_game(environment_with_game_info_ext, &untouched) == true);
    check_file(vfs, "./hello.txt", HELLO);
    libretro_physfs_unload_game();

    // Information of other content, as from retro_load_game_special(), is no help, which
    // leaves retro_get_system_info() to tell.
    ext.full_path = "resources/sub";
    need_fullpath = true;
    CHECK(libretro_physfs_load_game(environment_with_game_info_ext, &untouched) == true);
    check_file(vfs, "./hello.txt", HELLO);
    libretro_physfs_unload_game();
    need_fullpath = false;
    CHECK(libretro_physfs_load_game(environment_with_game_info_ext, &game) == true);
    check_file(vfs, "./hello.txt", HELLO);
    libretro_physfs_unload_game();
    game_info_ext = NULL;

    // Content can be loaded from its path or its data without a retro_game_info, which leaves
    // out retro_get_system_info(), whatever it says.
    archive = fopen("resources/resources.zip", "rb");
    CHECK(fread(data, 1, 65536, archive) == game.size);
    fclose(archive);
    need_fullpath = true;
    CHECK(libretro_physfs_load_content(environment, NULL, NULL, 0) == false);
    CHECK(libretro_physfs_load_content(environment, "", data, 0) == false);
    CHECK(PHYSFS_isInit() == 0);
    CHECK(libretro_physfs_load_content(environment, NULL, data, game.size) == true);
    memset(data, 0, game.size);
    check_file(vfs, "./sub/nested.txt", "nested\n");
    libretro_physfs_unload_game();
    need_fullpath = false;
    CHECK(libretro_physfs_load_content(environment, "resources/resources.zip", NULL, 0) == true);
    check_file(vfs, "./hello.txt", HELLO);
    libretro_physfs_unload_game();
    CHECK(libretro_physfs_load_content(environment, "resources/sub/nested.txt", data, game.size) == true);
    check_file(vfs, "./nested.txt", "nested\n");
    libretro_physfs_unload_game();

    free(data);
    need_fullpath = true;

    // PhysFS can be initialized ahead of loading, to set it up some other way. It is then
    // left as it was, with only what was loaded unmounted.
    // PhysFS for libretro is given the environment callback.
    CHECK(PHYSFS_init((const char*)(uintptr_t)environment_with_directories) != 0);
    CHECK(PHYSFS_mount("resources/sub", "mine", 1) != 0);
    CHECK(load_game(environment_with_directories, "resources/resources.zip") == true);
    check_file(vfs, "./hello.txt", HELLO);
    check_file(vfs, "./mine/nested.txt", "nested\n");
    libretro_physfs_unload_game();
    CHECK(PHYSFS_isInit() != 0);
    check_file(vfs, "./mine/nested.txt", "nested\n");
    CHECK(PHYSFS_exists("hello.txt") == 0);
    CHECK(PHYSFS_exists(LIBRETRO_PHYSFS_SAVE_DIRECTORY) == 0);

    // The same goes for a load that fails, and for content that was mounted ahead of loading.
    CHECK(load_game(environment, "resources/missing.zip") == false);
    CHECK(load_game(environment, "resources/sub") == true);
    libretro_physfs_unload_game();
    CHECK(PHYSFS_isInit() != 0);
    check_file(vfs, "./mine/nested.txt", "nested\n");
    CHECK(PHYSFS_deinit() != 0);

    // Loading the same content twice mounts it once.
    CHECK(load_game(environment, "resources/resources.zip") == true);
    CHECK(load_game(environment, "resources/resources.zip") == true);
    check_file(vfs, "./hello.txt", HELLO);
    libretro_physfs_unload_game();
    CHECK(PHYSFS_isInit() == 0);

    // Unloading what was never loaded is harmless.
    CHECK(libretro_physfs_unload_game() == true);

    // PhysFS refuses to unmount content that a file is open in, which is left mounted, for
    // unloading again once the file is closed.
    CHECK(load_game(environment, "resources/resources.zip") == true);
    struct retro_vfs_file_handle* held = vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
    CHECK(held != NULL);
    CHECK(libretro_physfs_unload_game() == false);
    CHECK(PHYSFS_isInit() != 0);
    check_file(vfs, "./hello.txt", HELLO);
    CHECK(vfs->close(held) == 0);
    CHECK(libretro_physfs_unload_game() == true);
    CHECK(PHYSFS_isInit() == 0);

    // The same goes for PhysFS that was initialized ahead of loading, where the rest of what
    // was loaded is unmounted already.
    CHECK(PHYSFS_init((const char*)(uintptr_t)environment_with_directories) != 0);
    CHECK(load_game(environment_with_directories, "resources/resources.zip") == true);
    held = vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
    CHECK(held != NULL);
    CHECK(libretro_physfs_unload_game() == false);
    CHECK(PHYSFS_exists("saves") == 0);
    check_file(vfs, "./hello.txt", HELLO);
    CHECK(vfs->close(held) == 0);
    CHECK(libretro_physfs_unload_game() == true);
    CHECK(PHYSFS_exists("hello.txt") == 0);
    CHECK(PHYSFS_isInit() != 0);
    CHECK(PHYSFS_deinit() != 0);

    // PhysFS that was deinitialized by someone else has nothing left to unmount.
    CHECK(load_game(environment, "resources/resources.zip") == true);
    CHECK(PHYSFS_deinit() != 0);
    CHECK(libretro_physfs_unload_game() == true);
}

static void test_read(struct retro_vfs_interface* vfs) {
    char buffer[64];

    // The path is reported back the way it was given, rather than the way PhysFS was asked.
    struct retro_vfs_file_handle* file = vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
    CHECK(file != NULL);
    CHECK(strcmp(vfs->get_path(file), "./hello.txt") == 0);
    CHECK(vfs->size(file) == HELLO_SIZE);
    CHECK(vfs->tell(file) == 0);

    // A read stops at the end of the file, and then has nothing more to give.
    CHECK(vfs->read(file, buffer, sizeof(buffer)) == HELLO_SIZE);
    CHECK(memcmp(buffer, HELLO, (size_t)HELLO_SIZE) == 0);
    CHECK(vfs->tell(file) == HELLO_SIZE);
    CHECK(vfs->read(file, buffer, sizeof(buffer)) == 0);

    // Seek from the start, the current position, and the end.
    CHECK(vfs->seek(file, 6, RETRO_VFS_SEEK_POSITION_START) == 0);
    CHECK(vfs->tell(file) == 6);
    CHECK(vfs->read(file, buffer, 4) == 4);
    CHECK(memcmp(buffer, "from", 4) == 0);
    CHECK(vfs->seek(file, -4, RETRO_VFS_SEEK_POSITION_CURRENT) == 0);
    CHECK(vfs->tell(file) == 6);
    CHECK(vfs->seek(file, -8, RETRO_VFS_SEEK_POSITION_END) == 0);
    CHECK(vfs->read(file, buffer, 6) == 6);
    CHECK(memcmp(buffer, "PhysFS", 6) == 0);

    // A position before the start of the file, or an unknown origin, is refused.
    CHECK(vfs->seek(file, -1, RETRO_VFS_SEEK_POSITION_START) == -1);
    CHECK(vfs->seek(file, -100, RETRO_VFS_SEEK_POSITION_END) == -1);
    CHECK(vfs->seek(file, 0, 42) == -1);

    CHECK(vfs->flush(file) == 0);
    CHECK(vfs->close(file) == 0);

    // NULL handles are refused, rather than crashing.
    CHECK(vfs->close(NULL) == -1);
    CHECK(vfs->size(NULL) == -1);
    CHECK(vfs->tell(NULL) == -1);
    CHECK(vfs->seek(NULL, 0, RETRO_VFS_SEEK_POSITION_START) == -1);
    CHECK(vfs->read(NULL, buffer, 1) == -1);
    CHECK(vfs->write(NULL, buffer, 1) == -1);
    CHECK(vfs->flush(NULL) == -1);
    CHECK(vfs->get_path(NULL) == NULL);
}

static void test_paths(struct retro_vfs_interface* vfs) {
    // Paths are cleaned up into what PhysFS accepts.
    check_file(vfs, "hello.txt", HELLO);
    check_file(vfs, "/hello.txt", HELLO);
    check_file(vfs, "././hello.txt", HELLO);
    check_file(vfs, ".//hello.txt", HELLO);
    check_file(vfs, "sub/../hello.txt", HELLO);
    check_file(vfs, "sub/../sub/nested.txt", "nested\n");
    check_file(vfs, ".\\sub\\nested.txt", "nested\n");

    // A path can't climb out of the content.
    CHECK(vfs->open("../hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_BAD_FILENAME);
    CHECK(vfs->open("sub/../../hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);

    // Missing paths, and paths that aren't a file.
    CHECK(vfs->open(NULL, RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_INVALID_ARGUMENT);
    CHECK(vfs->open("", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(vfs->open("./missing.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_NOT_FOUND);
    CHECK(vfs->open("./sub", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_NOT_A_FILE);
    CHECK(vfs->open("/", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
}

static void test_read_only(struct retro_vfs_interface* vfs) {
    // Files are only opened for reading, which never creates one.
    CHECK(vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_WRITE, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_READ_ONLY);
    CHECK(vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_READ_WRITE, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_WRITE | RETRO_VFS_FILE_ACCESS_UPDATE_EXISTING, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(vfs->open("./hello.txt", 0, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);
    CHECK(vfs->open("./new.txt", RETRO_VFS_FILE_ACCESS_WRITE, RETRO_VFS_FILE_ACCESS_HINT_NONE) == NULL);

    // Every call that would change something fails.
    struct retro_vfs_file_handle* file = vfs->open("./hello.txt", RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
    CHECK(file != NULL);
    CHECK(vfs->write(file, "x", 1) == -1);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_READ_ONLY);
#if LIBRETRO_PHYSFS_VFS_VERSION >= 2
    CHECK(vfs->truncate(file, 0) == -1);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_READ_ONLY);
#endif
    CHECK(vfs->close(file) == 0);

    CHECK(vfs->remove("./hello.txt") == -1);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_READ_ONLY);
    CHECK(vfs->rename("./hello.txt", "./renamed.txt") == -1);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_READ_ONLY);
#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
    CHECK(vfs->mkdir("./new") == -1);
    CHECK(PHYSFS_getLastErrorCode() == PHYSFS_ERR_READ_ONLY);
#endif

    // The content is as it was.
    check_file(vfs, "./hello.txt", HELLO);
}

#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
// What every file and directory is reported as.
#define STAT_VALID RETRO_VFS_STAT_IS_VALID

static void test_stat(struct retro_vfs_interface* vfs) {
    int32_t size = -1;
    CHECK(vfs->stat("./hello.txt", &size) == STAT_VALID);
    CHECK(size == HELLO_SIZE);

    // The size is optional.
    CHECK(vfs->stat("./hello.txt", NULL) == STAT_VALID);

    // Directories, including the root, have no size.
    size = -1;
    CHECK(vfs->stat("./sub", &size) == (STAT_VALID | RETRO_VFS_STAT_IS_DIRECTORY));
    CHECK(size == 0);
    CHECK(vfs->stat("/", NULL) == (STAT_VALID | RETRO_VFS_STAT_IS_DIRECTORY));
    CHECK(vfs->stat(".", NULL) == (STAT_VALID | RETRO_VFS_STAT_IS_DIRECTORY));

    // What isn't there is reported as invalid, and leaves the size alone.
    size = -1;
    CHECK(vfs->stat("./missing.txt", &size) == 0);
    CHECK(size == -1);
    CHECK(vfs->stat(NULL, NULL) == 0);
    CHECK(vfs->stat("", NULL) == 0);
    CHECK(vfs->stat("..", NULL) == 0);

#if LIBRETRO_PHYSFS_VFS_VERSION >= 4
    // The same goes for the 64-bit size.
    int64_t size64 = -1;
    CHECK(vfs->stat_64("./hello.txt", &size64) == STAT_VALID);
    CHECK(size64 == HELLO_SIZE);
    CHECK(vfs->stat_64("./hello.txt", NULL) == STAT_VALID);
    size64 = -1;
    CHECK(vfs->stat_64("./sub", &size64) == (STAT_VALID | RETRO_VFS_STAT_IS_DIRECTORY));
    CHECK(size64 == 0);
    size64 = -1;
    CHECK(vfs->stat_64("./missing.txt", &size64) == 0);
    CHECK(size64 == -1);
    CHECK(vfs->stat_64(NULL, NULL) == 0);
    CHECK(vfs->stat_64("..", NULL) == 0);
#endif
}

static void test_directory(struct retro_vfs_interface* vfs) {
    // Hidden files are only listed when asked for. PhysFS never lists "." and "..".
    check_directory(vfs, "/", false, "hello.txt\nresources.zip\nsub/\n");
    check_directory(vfs, ".", true, ".hidden\nhello.txt\nresources.zip\nsub/\n");
    check_directory(vfs, "./sub/", true, "nested.txt\n");

    // Only directories that exist can be opened.
    CHECK(vfs->opendir("./missing", false) == NULL);
    CHECK(vfs->opendir("./hello.txt", false) == NULL);
    CHECK(vfs->opendir(NULL, false) == NULL);
    CHECK(vfs->opendir("..", false) == NULL);

    // NULL handles are refused, rather than crashing.
    CHECK(vfs->readdir(NULL) == false);
    CHECK(vfs->dirent_get_name(NULL) == NULL);
    CHECK(vfs->dirent_is_dir(NULL) == false);
    CHECK(vfs->closedir(NULL) == -1);
}
#endif  // LIBRETRO_PHYSFS_VFS_VERSION >= 3

int main(void) {
    struct retro_vfs_interface* vfs = libretro_physfs_vfs_interface();

    test_interface_info();
    test_load_game(vfs);

    // The rest reads from the resources directory, and then from the zip archive of it.
    CHECK(load_game(environment, "resources") == true);
    test_read(vfs);
    test_paths(vfs);
    test_read_only(vfs);
#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
    test_stat(vfs);
    test_directory(vfs);
#endif
    libretro_physfs_unload_game();

    CHECK(load_game(environment, "resources/resources.zip") == true);
    test_read(vfs);
    test_paths(vfs);
    test_read_only(vfs);
#if LIBRETRO_PHYSFS_VFS_VERSION >= 3
    test_stat(vfs);
    check_directory(vfs, "/", true, "hello.txt\nsub/\n");
#endif
    libretro_physfs_unload_game();

    printf("libretro_physfs: VFS API v%d tests passed\n", LIBRETRO_PHYSFS_VFS_VERSION);

    return 0;
}
