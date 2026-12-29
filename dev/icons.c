/*
 * Icon thumbnails: the console's game icons are 512x512 PNG files of up to
 * ~500 KB each. Decoding and scaling a dozen of them in the browser is what
 * makes the page stutter on the PS5. This module makes small JPEG copies on
 * the console once and caches them on disk, so the page only receives small,
 * quickly decoded images.
 */

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "config.h"
#include "icons.h"
#include "server.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wtype-limits"
#include "stb/stb_image.h"
#include "stb/stb_image_write.h"
#pragma GCC diagnostic pop

/* Background color transparent icon pixels are blended over. */
#define THUMB_BG_R 0x1b
#define THUMB_BG_G 0x22
#define THUMB_BG_B 0x38

#define THUMB_JPEG_QUALITY 85

typedef struct {
    uint8_t *data;
    size_t length;
    size_t capacity;
    int failed;
} outbuf_t;

static void outbuf_write(void *ctx, void *data, int size) {
    outbuf_t *b = (outbuf_t *)ctx;
    uint8_t *grown;
    size_t capacity;

    if(b->failed || size <= 0) {
        return;
    }
    if(b->length + (size_t)size > b->capacity) {
        capacity = b->capacity ? b->capacity : 16384;
        while(capacity < b->length + (size_t)size) {
            capacity *= 2;
        }
        grown = (uint8_t *)realloc(b->data, capacity);
        if(!grown) {
            b->failed = 1;
            return;
        }
        b->data = grown;
        b->capacity = capacity;
    }
    memcpy(b->data + b->length, data, (size_t)size);
    b->length += (size_t)size;
}

static uint8_t *read_whole_file(const char *path, size_t *length) {
    struct stat st;
    uint8_t *data;
    size_t done = 0;
    int fd = open(path, O_RDONLY);

    if(fd < 0) {
        return NULL;
    }
    if(fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 ||
       st.st_size > (16 * 1024 * 1024)) {
        close(fd);
        return NULL;
    }
    data = (uint8_t *)malloc((size_t)st.st_size);
    if(!data) {
        close(fd);
        return NULL;
    }
    while(done < (size_t)st.st_size) {
        ssize_t n = read(fd, data + done, (size_t)st.st_size - done);
        if(n < 0 && errno == EINTR) {
            continue;
        }
        if(n <= 0) {
            break;
        }
        done += (size_t)n;
    }
    close(fd);
    if(done != (size_t)st.st_size) {
        free(data);
        return NULL;
    }
    *length = done;
    return data;
}

static int mkdir_p(const char *path) {
    char buffer[256];
    size_t length = strlen(path);
    size_t i;

    if(length == 0 || length >= sizeof buffer) {
        return -1;
    }
    memcpy(buffer, path, length + 1);
    for(i = 1; i < length; i++) {
        if(buffer[i] == '/') {
            buffer[i] = '\0';
            if(mkdir(buffer, 0777) != 0 && errno != EEXIST) {
                return -1;
            }
            buffer[i] = '/';
        }
    }
    return (mkdir(buffer, 0777) == 0 || errno == EEXIST) ? 0 : -1;
}

/* A cache entry is usable only when it is a complete JPEG: some bytes and the
 * JPEG start marker. A truncated file from a bad write is made again. */
static int cache_is_usable(const char *path) {
    struct stat st;
    unsigned char magic[2];
    int fd;

    if(stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 128) {
        return 0;
    }
    fd = open(path, O_RDONLY);
    if(fd < 0) {
        return 0;
    }
    if(read(fd, magic, sizeof magic) != (ssize_t)sizeof magic) {
        close(fd);
        return 0;
    }
    close(fd);
    return magic[0] == 0xFF && magic[1] == 0xD8;
}

/* Best effort: a cache that cannot be written still serves this response. The
 * temp name is unique per call, so two request threads making the same
 * thumbnail at once never write the same temp file. The cache file only
 * appears complete: it is renamed into place after the whole write. */
static void write_cache_file(const char *path, const uint8_t *data,
                             size_t length) {
    static unsigned counter = 0;
    char temp[300];
    unsigned tag = (unsigned)getpid() * 65536u +
                   (__atomic_add_fetch(&counter, 1u, __ATOMIC_RELAXED) & 0xFFFFu);
    int fd;

    if(mkdir_p(PLAYTIME_THUMB_DIR) != 0) {
        return;
    }
    if(snprintf(temp, sizeof temp, "%s.%u.tmp", path, tag) >= (int)sizeof temp) {
        return;
    }
    fd = open(temp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if(fd < 0) {
        return;
    }
    while(length > 0) {
        ssize_t n = write(fd, data, length);
        if(n < 0 && errno == EINTR) {
            continue;
        }
        if(n <= 0) {
            close(fd);
            unlink(temp);
            return;
        }
        data += n;
        length -= (size_t)n;
    }
    if(close(fd) != 0 || rename(temp, path) != 0) {
        unlink(temp);
    }
}

/* Area-average (box) downscale of an RGBA image to RGB over THUMB_BG.
 * The source is always larger than the target here; box filtering gives
 * clean edges without needing a heavier resampler. */
static void downscale_rgba_to_rgb(const uint8_t *src, int sw, int sh,
                                  uint8_t *dst, int dw, int dh) {
    int y, x;

    for(y = 0; y < dh; y++) {
        int y0 = (int)((int64_t)y * sh / dh);
        int y1 = (int)((int64_t)(y + 1) * sh / dh);
        if(y1 <= y0) {
            y1 = y0 + 1;
        }
        for(x = 0; x < dw; x++) {
            int x0 = (int)((int64_t)x * sw / dw);
            int x1 = (int)((int64_t)(x + 1) * sw / dw);
            uint64_t r = 0, g = 0, b = 0, a = 0, total;
            int yy, xx;
            uint8_t *out = dst + ((size_t)y * (size_t)dw + (size_t)x) * 3;

            if(x1 <= x0) {
                x1 = x0 + 1;
            }
            for(yy = y0; yy < y1 && yy < sh; yy++) {
                const uint8_t *row = src + ((size_t)yy * (size_t)sw + (size_t)x0) * 4;
                for(xx = x0; xx < x1 && xx < sw; xx++, row += 4) {
                    uint64_t alpha = row[3];
                    r += (uint64_t)row[0] * alpha;
                    g += (uint64_t)row[1] * alpha;
                    b += (uint64_t)row[2] * alpha;
                    a += alpha;
                }
            }
            total = (uint64_t)(x1 - x0) * (uint64_t)(y1 - y0) * 255u;
            if(total == 0) {
                out[0] = THUMB_BG_R;
                out[1] = THUMB_BG_G;
                out[2] = THUMB_BG_B;
                continue;
            }
            r += (uint64_t)THUMB_BG_R * (total - a);
            g += (uint64_t)THUMB_BG_G * (total - a);
            b += (uint64_t)THUMB_BG_B * (total - a);
            out[0] = (uint8_t)((r + total / 2) / total);
            out[1] = (uint8_t)((g + total / 2) / total);
            out[2] = (uint8_t)((b + total / 2) / total);
        }
    }
}

int icons_serve_jpeg(int client_fd, const char *title_id, const char *icon_path,
                     int size) {
    struct stat st;
    char cache_path[256];
    uint8_t *source = NULL;
    uint8_t *pixels = NULL;
    uint8_t *rgb = NULL;
    size_t source_length = 0;
    int width = 0, height = 0, channels = 0;
    int dw, dh;
    outbuf_t jpeg = {0};
    double scale;

    if(size <= 0 || size > 1024 || stat(icon_path, &st) != 0) {
        return -1;
    }
    /* The key holds the source size and change time, so a replaced icon (even
     * one with the same file size) makes a new thumbnail. */
    if(snprintf(cache_path, sizeof cache_path,
                PLAYTIME_THUMB_DIR "/%s_%lld_%lld_%d.jpg", title_id,
                (long long)st.st_size, (long long)st.st_mtime, size) >=
       (int)sizeof cache_path) {
        return -1;
    }
    if(cache_is_usable(cache_path)) {
        return server_send_file(client_fd, cache_path, "image/jpeg") == 0 ? 0 : -1;
    }
    unlink(cache_path); /* bad or partial entry: drop it and make a fresh one */

    source = read_whole_file(icon_path, &source_length);
    if(!source) {
        return -1;
    }
    pixels = stbi_load_from_memory(source, (int)source_length, &width, &height,
                                   &channels, 4);
    free(source);
    if(!pixels || width <= 0 || height <= 0) {
        if(pixels) {
            stbi_image_free(pixels);
        }
        return -1;
    }

    scale = (double)size / (double)(width > height ? width : height);
    if(scale > 1.0) {
        scale = 1.0;
    }
    dw = (int)(width * scale + 0.5);
    dh = (int)(height * scale + 0.5);
    if(dw < 1) {
        dw = 1;
    }
    if(dh < 1) {
        dh = 1;
    }
    rgb = (uint8_t *)malloc((size_t)dw * (size_t)dh * 3);
    if(!rgb) {
        stbi_image_free(pixels);
        return -1;
    }
    downscale_rgba_to_rgb(pixels, width, height, rgb, dw, dh);
    stbi_image_free(pixels);

    if(!stbi_write_jpg_to_func(outbuf_write, &jpeg, dw, dh, 3, rgb,
                               THUMB_JPEG_QUALITY) || jpeg.failed ||
       jpeg.length == 0) {
        free(rgb);
        free(jpeg.data);
        return -1;
    }
    free(rgb);

    write_cache_file(cache_path, jpeg.data, jpeg.length);
    server_send(client_fd, 200, "image/jpeg", (const char *)jpeg.data,
                jpeg.length, 1);
    free(jpeg.data);
    return 0;
}
