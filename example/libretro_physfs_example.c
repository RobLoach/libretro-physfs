/**
 * libretro_physfs example core
 *
 * Load content.zip with it, or the hello.txt of the content directory. The core mounts what
 * it was loaded with into PhysFS, and from then on does all of its file access with the
 * libretro VFS API, as served by PhysFS: it lists the content, and shows the text of hello.txt
 * as a message.
 */

#include <stdlib.h>
#include <string.h>

#include "libretro.h"
#include "physfs.h"

#define LIBRETRO_PHYSFS_IMPLEMENTATION
#include "libretro_physfs.h"

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240

// How many frames the message is shown for, before it is shown again.
#define MESSAGE_FRAMES 300

static retro_environment_t environ_cb;
static retro_video_refresh_t video_cb;
static retro_input_poll_t input_poll_cb;
static retro_log_printf_t log_cb;

// The text of hello.txt.
static char* message;
static unsigned frame;

// A black screen, for the frontend to show the message on top of.
static uint16_t framebuffer[SCREEN_WIDTH * SCREEN_HEIGHT];

/**
 * Loads a text file through a VFS interface.
 *
 * @return The text, to be freed with free(). NULL on failure.
 */
static char* load_text(struct retro_vfs_interface* vfs, const char* path) {
    struct retro_vfs_file_handle* file = vfs->open(path, RETRO_VFS_FILE_ACCESS_READ, RETRO_VFS_FILE_ACCESS_HINT_NONE);
    if (file == NULL) {
        return NULL;
    }

    int64_t size = vfs->size(file);
    char* text = size >= 0 ? (char*)malloc((size_t)size + 1) : NULL;
    if (text != NULL && vfs->read(file, text, (uint64_t)size) == size) {
        text[size] = '\0';
    }
    else {
        free(text);
        text = NULL;
    }

    vfs->close(file);
    return text;
}

/**
 * Logs what is in a directory, through a VFS interface.
 */
static void log_directory(struct retro_vfs_interface* vfs, const char* path) {
    struct retro_vfs_dir_handle* dir = vfs->opendir(path, false);
    if (dir == NULL) {
        return;
    }

    while (vfs->readdir(dir)) {
        log_cb(RETRO_LOG_INFO, "  %s%s\n", vfs->dirent_get_name(dir), vfs->dirent_is_dir(dir) ? "/" : "");
    }

    vfs->closedir(dir);
}

// Stands in for the log interface of a frontend that doesn't have one.
static void RETRO_CALLCONV no_log(enum retro_log_level level, const char* fmt, ...) {
    (void)level;
    (void)fmt;
}

RETRO_API void retro_set_environment(retro_environment_t cb) {
    environ_cb = cb;

    // log_cb is called without checking it, so it always has to point at something.
    struct retro_log_callback logging = { NULL };
    log_cb = cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging) && logging.log != NULL ? logging.log : no_log;
}

RETRO_API bool retro_load_game(const struct retro_game_info* game) {
    // Mount the content as the root of the PhysFS tree: the archive, the directory, or the
    // directory that the file is in.
    if (!libretro_physfs_load_game(environ_cb, game)) {
        log_cb(RETRO_LOG_ERROR, "Failed to mount the content. Load content.zip to run the libretro_physfs example\n");
        return false;
    }

    // Every file is read with the libretro VFS API, and served by PhysFS. With libretro-common,
    // hand libretro_physfs_vfs_interface_info() to filestream_vfs_init() instead, to have its
    // filestream functions do the same.
    struct retro_vfs_interface* vfs = libretro_physfs_vfs_interface();

    message = load_text(vfs, "hello.txt");
    if (message == NULL) {
        log_cb(RETRO_LOG_ERROR, "Failed to load hello.txt from %s: %s\n", game->path, PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
        libretro_physfs_unload_game();
        return false;
    }

    // The message is the first line of the text.
    message[strcspn(message, "\r\n")] = '\0';

    log_cb(RETRO_LOG_INFO, "Mounted %s, containing:\n", game->path);
    log_directory(vfs, "/");
    log_cb(RETRO_LOG_INFO, "hello.txt: %s\n", message);

    frame = 0;
    return true;
}

RETRO_API void retro_unload_game(void) {
    free(message);
    message = NULL;

    libretro_physfs_unload_game();
}

RETRO_API void retro_run(void) {
    input_poll_cb();

    // Have the frontend show the text, and keep it on screen.
    if (frame++ % MESSAGE_FRAMES == 0) {
        struct retro_message text = { message, MESSAGE_FRAMES };
        environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE, &text);
    }

    video_cb(framebuffer, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH * sizeof(uint16_t));
}

RETRO_API void retro_get_system_info(struct retro_system_info* info) {
    memset(info, 0, sizeof(*info));
    info->library_name = "libretro_physfs example";
    info->library_version = "0.1.0";
    info->valid_extensions = "zip|txt";

    // Have the frontend give the path of the content rather than its data, which is what lets
    // hello.txt be loaded by itself, and keep it from extracting the archive.
    info->need_fullpath = true;
    info->block_extract = true;
}

RETRO_API void retro_get_system_av_info(struct retro_system_av_info* info) {
    memset(info, 0, sizeof(*info));
    info->geometry.base_width = SCREEN_WIDTH;
    info->geometry.base_height = SCREEN_HEIGHT;
    info->geometry.max_width = SCREEN_WIDTH;
    info->geometry.max_height = SCREEN_HEIGHT;
    info->timing.fps = 60.0;
    info->timing.sample_rate = 44100.0;
}

// The rest of the libretro API, which the example has no use for.
RETRO_API unsigned retro_api_version(void) { return RETRO_API_VERSION; }
RETRO_API void retro_init(void) {}
RETRO_API void retro_deinit(void) {}
RETRO_API void retro_reset(void) { frame = 0; }
RETRO_API void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
RETRO_API void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { (void)cb; }
RETRO_API void retro_set_input_poll(retro_input_poll_t cb) { input_poll_cb = cb; }
RETRO_API void retro_set_input_state(retro_input_state_t cb) { (void)cb; }
RETRO_API void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }
RETRO_API bool retro_load_game_special(unsigned type, const struct retro_game_info* info, size_t num) { (void)type; (void)info; (void)num; return false; }
RETRO_API unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
RETRO_API size_t retro_serialize_size(void) { return 0; }
RETRO_API bool retro_serialize(void* data, size_t size) { (void)data; (void)size; return false; }
RETRO_API bool retro_unserialize(const void* data, size_t size) { (void)data; (void)size; return false; }
RETRO_API void retro_cheat_reset(void) {}
RETRO_API void retro_cheat_set(unsigned index, bool enabled, const char* code) { (void)index; (void)enabled; (void)code; }
RETRO_API void* retro_get_memory_data(unsigned id) { (void)id; return NULL; }
RETRO_API size_t retro_get_memory_size(unsigned id) { (void)id; return 0; }
