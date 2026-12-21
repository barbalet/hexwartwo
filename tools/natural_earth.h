// Small reader for the Natural Earth point, polygon and polyline layers.
// Accept only the little-endian two-dimensional shapefiles used by this sheet.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    double x, y;
} Point;
typedef struct {
    uint8_t *data;
    size_t size;
} Bytes;
static void require(int ok, const char *why) {
    if (!ok) {
        fprintf(stderr, "Map compiler: %s\n", why);
        exit(1);
    }
}
static Bytes load(const char *file) {
    FILE *f = fopen(file, "rb");
    require(f != NULL, file);
    require(fseek(f, 0, SEEK_END) == 0, file);
    long size = ftell(f);
    rewind(f);
    require(size > 0 && size < 200000000, file);
    uint8_t *data = malloc(size);
    require(data && fread(data, 1, size, f) == (size_t)size, file);
    fclose(f);
    return (Bytes){data, size};
}
static uint32_t little(const unsigned char *p) {
    uint32_t n;
    memcpy(&n, p, 4);
    return n;
}
static uint32_t big(const unsigned char *p) {
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}
static Point point(const unsigned char *p) {
    Point v;
    memcpy(&v, p, sizeof v);
    return v;
}
typedef struct {
    Bytes shp, db;
    size_t offset, header, stride;
    int index, n, parts, type;
    const uint8_t *points, *starts;
    Point lo, hi;
} Shape;
static Shape open_layer(const char *name) {
    char file[256];
    snprintf(file, sizeof file, ".build/geo/ne_10m_%s.shp", name);
    Shape s = {.shp = load(file), .offset = 100};
    snprintf(file, sizeof file, ".build/geo/ne_10m_%s.dbf", name);
    s.db = load(file);
    require(s.db.size >= 32 && s.shp.size >= 100 && little(s.shp.data + 28) == 1000, name);
    s.header = s.db.data[8] + 256 * s.db.data[9];
    s.stride = s.db.data[10] + 256 * s.db.data[11];
    require(s.header <= s.db.size && s.header >= 33 && s.stride > 0, name);
    return s;
}
static void close_layer(Shape *s) {
    free(s->shp.data);
    free(s->db.data);
}
static int next_shape(Shape *s) {
    while (s->offset < s->shp.size) {
        require(s->offset + 12 <= s->shp.size, "truncated feature");
        const unsigned char *p = s->shp.data + s->offset + 8;
        size_t len = 2ull * big(p - 4);
        s->offset += len + 8;
        s->index++;
        require(len >= 4 && s->offset <= s->shp.size && s->header + s->index * s->stride <= s->db.size,
                "bad record");
        s->type = little(p);
        if (s->type == 0)
            continue;
        if (s->type == 1) {
            require(len >= 20, "bad point");
            s->lo = s->hi = point(p + 4);
        } else {
            require(len >= 44 && (s->type == 3 || s->type == 5), "unsupported shape type");
            s->lo = point(p + 4);
            s->hi = point(p + 20);
            s->parts = little(p + 36);
            s->n = little(p + 40);
            require(s->parts > 0 && s->n > 0 && 44 + 4ull * s->parts + 16ull * s->n <= len,
                    "invalid shape");
            s->starts = p + 44;
            s->points = s->starts + s->parts * 4;
        }
        if (s->hi.x >= -18 && s->lo.x <= 21 && s->hi.y >= 29 && s->lo.y <= 56)
            return 1;
    }
    return 0;
}
static int start(const Shape *s, int part) {
    if (part == s->parts)
        return s->n;
    int i = little(s->starts + part * 4);
    require(i >= 0 && i < s->n, "invalid part");
    return i;
}
static const char *field(const Shape *s, const char *key) {
    static char buf[256];
    size_t offset = 1;
    for (size_t i = 32; i + 32 <= s->header; i += 32) {
        const unsigned char *p = s->db.data + i;
        int n = p[16];
        if (!strncmp((const char *)p, key, 11)) {
            require(offset + n <= s->stride, key);
            memcpy(buf, s->db.data + s->header + (s->index - 1) * s->stride + offset, n);
            while (n > 0 && buf[n - 1] == ' ')
                n--;
            buf[n] = 0;
            return buf;
        }
        offset += n;
    }
    require(0, key);
    return NULL;
}
