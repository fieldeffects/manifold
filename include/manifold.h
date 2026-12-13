#ifndef MANIFOLD_H
#define MANIFOLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * manifold.h - reference reader for the manifold format (see SPEC.md).
 *
 * Covers: the manifoldscm manifest grammar (SPEC.md section 4), the packed
 * container layout (section 3), PLANE layer decoding (section 6) and the
 * validation rules of section 10.
 */

/* Limits from SPEC.md section 11. */
#define MANIFOLD_MAX_MANIFEST (1u << 26)   /* 64 MiB manifest */
#define MANIFOLD_MAX_DIM      (1u << 24)   /* per-axis voxel count */
#define MANIFOLD_MAX_DIM_PROD (1ull << 40) /* total voxels */
#define MANIFOLD_MAX_LAYERS   (1u << 20)   /* per layer list / chunks / file refs */
#define MANIFOLD_MAX_STRING   4096u
#define MANIFOLD_MAX_DEPTH    64u
#define MANIFOLD_MAX_LAYER_PX (1u << 26)   /* w*h of one layer image */
#define MANIFOLD_MAX_NODES    (1u << 22)   /* manifest s-expression nodes */

typedef enum : uint8_t {
    MANIFOLD_LIST,
    MANIFOLD_SYMBOL,
    MANIFOLD_INT,
    MANIFOLD_REAL,
    MANIFOLD_STRING
} ManifoldKind;

typedef struct ManifoldNode {
    ManifoldKind kind;
    size_t line;              /* 1-based source line */
    struct ManifoldNode **items;   /* MANIFOLD_LIST children */
    size_t count, cap;
    char *text;               /* MANIFOLD_SYMBOL / MANIFOLD_STRING (unescaped, NUL-terminated) */
    int64_t i;                /* MANIFOLD_INT */
    double d;                 /* MANIFOLD_REAL */
} ManifoldNode;

typedef struct {
    ManifoldNode *root;        /* NULL on parse error */
    char *error;              /* malloc'd message, NULL on success */
    size_t err_line;
} ManifoldDoc;

[[nodiscard]] ManifoldDoc manifoldscm_parse(const char *src, size_t len);
[[nodiscard]] ManifoldDoc manifoldscm_parse_file(const char *path);
void manifold_doc_free(ManifoldDoc doc);

/* List accessors. manifold_key returns the first (key ...) child list;
 * manifold_val returns its second element. Duplicate keys: first wins (SPEC 4). */
[[nodiscard]] const ManifoldNode *manifold_key(const ManifoldNode *list, const char *key);
[[nodiscard]] const ManifoldNode *manifold_val(const ManifoldNode *list, const char *key);
[[nodiscard]] bool manifold_get_int(const ManifoldNode *list, const char *key, int64_t *out);
/* Text of a string or symbol value (e.g. "tree" or axis z). */
[[nodiscard]] const char *manifold_get_str(const ManifoldNode *list, const char *key);

/* All (layer ...) entries in document order (SPEC 3.1). Returns count;
 * *out is a malloc'd array the caller frees. */
[[nodiscard]] size_t manifold_collect_layers(const ManifoldNode *root, const ManifoldNode ***out);

typedef enum : uint8_t {
    MANIFOLD_OK = 0,
    MANIFOLD_EIO,      /* IO / parse failure */
    MANIFOLD_EFORMAT,  /* malformed bytes */
    MANIFOLD_ELIMIT,   /* a SPEC 11 limit was exceeded */
    MANIFOLD_EVALID    /* semantic validation failure */
} ManifoldStatus;

/* --- PLANE layer images (SPEC 6) --- */

typedef struct {
    uint32_t width, height;
    uint8_t shift;             /* always 5 for MANIFOLD layers (32-bit RGBA8 chunks) */
    uint32_t flags;
    unsigned char *pixels;    /* RGBA8, width*height*4 bytes */
} ManifoldImage;

[[nodiscard]] ManifoldStatus manifold_image_decode(const unsigned char *data, size_t len,
                                          ManifoldImage *img, size_t *consumed,
                                          char *err, size_t errlen);
/* Scan without allocating pixels: returns dimensions and exact stream length. */
[[nodiscard]] ManifoldStatus manifold_image_scan(const unsigned char *data, size_t len,
                                        uint32_t *width, uint32_t *height,
                                        size_t *consumed, char *err, size_t errlen);
void manifold_image_free(ManifoldImage *img);

/* --- Packed .manifold container (SPEC 3) --- */

typedef struct {
    ManifoldDoc doc;
    unsigned char *data;      /* whole file, owned */
    size_t size;
    const ManifoldNode **layers;   /* document order */
    size_t nlayers;
    size_t *off, *len;        /* per-layer PLANE stream inside data */
} ManifoldPacked;

[[nodiscard]] ManifoldStatus manifold_open_packed(const char *path, ManifoldPacked *out,
                                         char *err, size_t errlen);
void manifold_packed_free(ManifoldPacked *p);

/* --- Validation (SPEC 10) --- */

typedef struct {
    char msg[256];
    size_t line;              /* 0 = no source line */
} ManifoldIssue;

typedef struct ManifoldSource {
    /* Fetch the PLANE bytes of one layer. Folder form: read the layer's
     * (file ...) path. Packed form: the next stream in document order. */
    ManifoldStatus (*load_layer)(void *ctx, const ManifoldNode *layer,
                            const unsigned char **data, size_t *len,
                            char *err, size_t errlen);
    /* Fetch and parse an external chunk .scm (may be NULL; then chunk
     * entries with (file ...) are reported as issues). */
    ManifoldStatus (*load_scm)(void *ctx, const char *path, ManifoldDoc *doc,
                          char *err, size_t errlen);
    void *ctx;
} ManifoldSource;

/* Returns the number of issues found (may exceed max_issues; only the
 * first max_issues are stored). */
[[nodiscard]] size_t manifold_validate(const ManifoldNode *root, const ManifoldSource *src,
                                  ManifoldIssue *issues, size_t max_issues);

#endif
