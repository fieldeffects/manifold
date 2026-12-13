/* plane.c - PLANE v1 layer reader for manifold layer images (SPEC.md section 6).
 * Layers are complete PLANE files whose 32-bit chunks are RGBA8 pixels (shift = 5). */

#include "manifold.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLANE_HEADER_SIZE 16

static uint32_t le32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static ManifoldStatus perr(ManifoldStatus st, char *err, size_t errlen, const char *msg) {
    if (err && errlen)
        snprintf(err, errlen, "%s", msg);
    return st;
}

/* Reads one PLANE stream. If img is non-NULL, pixels are stored there;
 * otherwise the stream is only scanned (used to find stream boundaries).
 * width/height always receive the image dimensions; *consumed receives the
 * exact stream length (16-byte header + payload; PLANE has no end marker). */
static ManifoldStatus plane_read_core(const unsigned char *d, size_t len, ManifoldImage *img,
                                       uint32_t *width, uint32_t *height, size_t *consumed,
                                       char *err, size_t errlen) {
    if (len < PLANE_HEADER_SIZE)
        return perr(MANIFOLD_EFORMAT, err, errlen, "truncated PLANE header");

    uint32_t w = le32(d);
    uint32_t h = le32(d + 4);
    uint8_t shift = d[8];
    uint32_t flags = le32(d + 9);
    /* bytes 13-15 reserved: ignored when reading */
    *width = w;
    *height = h;
    if (w == 0 || h == 0)
        return perr(MANIFOLD_EFORMAT, err, errlen, "PLANE zero dimension");
    if (shift != 5)
        return perr(MANIFOLD_EFORMAT, err, errlen, "layer PLANE shift must be 5 (32-bit RGBA8 chunks)");
    uint64_t total = (uint64_t)w * h;
    if (total > MANIFOLD_MAX_LAYER_PX)
        return perr(MANIFOLD_ELIMIT, err, errlen, "layer exceeds pixel limit");

    size_t stride = (size_t)w * 4; /* shift 5: stride = width << (shift - 3) = width*4 */
    size_t payload = (size_t)h * stride;
    if (len - PLANE_HEADER_SIZE < payload)
        return perr(MANIFOLD_EFORMAT, err, errlen, "truncated PLANE payload");

    if (img) {
        unsigned char *px = malloc(payload);
        if (!px)
            return perr(MANIFOLD_EIO, err, errlen, "out of memory");
        memcpy(px, d + PLANE_HEADER_SIZE, payload);
        img->width = w;
        img->height = h;
        img->shift = shift;
        img->flags = flags;
        img->pixels = px;
    }
    *consumed = PLANE_HEADER_SIZE + payload;
    return MANIFOLD_OK;
}

ManifoldStatus manifold_image_decode(const unsigned char *data, size_t len, ManifoldImage *img,
                           size_t *consumed, char *err, size_t errlen) {
    img->pixels = nullptr;
    uint32_t w, h;
    return plane_read_core(data, len, img, &w, &h, consumed, err, errlen);
}

ManifoldStatus manifold_image_scan(const unsigned char *data, size_t len, uint32_t *width,
                         uint32_t *height, size_t *consumed, char *err, size_t errlen) {
    return plane_read_core(data, len, nullptr, width, height, consumed, err, errlen);
}

void manifold_image_free(ManifoldImage *img) {
    if (img) {
        free(img->pixels);
        img->pixels = nullptr;
    }
}
