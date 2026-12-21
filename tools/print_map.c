// Standalone tiled JPEG export, in hex-radius coordinates. No browser runtime.
#include "art.h"
#include <cairo.h>
#include <ctype.h>
#include <jpeglib.h>
#include <stdint.h>
#include <stdlib.h>

enum { PAPER = 0xf9f0d8, INK = 0x213c3d, RED = 0x9b3b2f, BLUE = 0x10668e, GOLD = 0xffba36 };
static const int colors[128] = {['p'] = 0xdedbb0, ['f'] = 0x8fae80, ['h'] = 0xc7b37b, ['m'] = 0xaf8861,
                                ['a'] = 0xbaa48c, ['d'] = 0xe8c48b, ['w'] = 0x91bc9d, ['l'] = 0x8bc4ca,
                                ['c'] = 0xacd4ce, ['s'] = 0x7ab1bc, ['o'] = 0x6095a7};
static cairo_t *c;
static const double S = 1.7320508075688772, pi = 3.141592653589793;
static double x(int p) { return S * (p % W + p / W % 2 * .5); }
static double y(int p) { return p / W * 1.5; }
static void color(unsigned v) {
    cairo_set_source_rgb(c, (v >> 16) / 255., ((v >> 8) & 255) / 255., (v & 255) / 255.);
}
static void line(double a, double b, double u, double v, int rgb, double width) {
    cairo_move_to(c, a, b);
    cairo_line_to(c, u, v);
    color(rgb);
    cairo_set_line_width(c, width);
    cairo_stroke(c);
}
static void disk(double a, double b, double r, int rgb) {
    cairo_arc(c, a, b, r, 0, 2 * pi);
    color(rgb);
    cairo_fill(c);
}
static void font(double size, int serif) {
    cairo_select_font_face(c, serif ? "Georgia" : "Arial", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(c, size);
}
static void text(const char *s, double a, double b, double size, int serif, int rgb, double halo) {
    font(size, serif);
    cairo_text_extents_t e;
    cairo_text_extents(c, s, &e);
    cairo_move_to(c, a - e.x_bearing - e.width / 2, b - e.y_bearing - e.height / 2);
    cairo_text_path(c, s);
    if (halo) {
        color(PAPER);
        cairo_set_line_width(c, halo);
        cairo_stroke_preserve(c);
    }
    color(rgb);
    cairo_fill(c);
}
static void hex(double a, double b, double r, int rgb) {
    for (int k = 0; k < 6; k++)
        cairo_line_to(c, a + r * sin(pi * k / 3), b - r * cos(pi * k / 3));
    cairo_close_path(c);
    color(rgb);
    cairo_fill_preserve(c);
    cairo_set_line_width(c, .024);
    cairo_set_source_rgba(c, .14, .23, .2, .32);
    cairo_stroke(c);
}
static void glyph(char ch, double a, double b) {
    cairo_save(c);
    cairo_translate(c, a, b);
    if (ch == 'f') {
        for (int j = -1; j <= 1; j++) {
            double u = j * .23, v = j ? .09 : -.12;
            line(u, v - .2, u, v + .26, INK, .045);
            cairo_move_to(c, u, v - .39);
            cairo_line_to(c, u - .17, v + .14);
            cairo_line_to(c, u + .17, v + .14);
            cairo_close_path(c);
            color(0x436e4d);
            cairo_fill(c);
        }
    } else if (ch == 'a' || ch == 'm') {
        for (int i = 1; i >= 0; i--) {
            double u = i ? .2 : -.14, h = i ? .22 : .4;
            cairo_move_to(c, u - .38, .26);
            cairo_line_to(c, u, -h);
            cairo_line_to(c, u + .38, .26);
            cairo_close_path(c);
            color(0x735139);
            cairo_fill(c);
            cairo_move_to(c, u, -h);
            cairo_line_to(c, u - .34, .23);
            cairo_line_to(c, u, .23);
            color(ch == 'a' ? PAPER : 0xe4c492);
            cairo_fill(c);
        }
    } else if (ch == 'w') {
        for (int i = 0; i < 2; i++)
            line(-.42, .19 * i, .42, .19 * i, 0x467969, .05);
        for (int i = -1; i <= 1; i++)
            line(0, 0, i * .24, -.35, 0x426853, .05);
    } else if (ch == 'h') {
        for (int j = 0; j < 2; j++) {
            double u = j ? .15 : -.15, v = j ? .2 : 0;
            cairo_move_to(c, u - .31, v);
            cairo_curve_to(c, u - .08, v - .25, u + .08, v - .25, u + .31, v);
            color(0x92713f);
            cairo_set_line_width(c, .05);
            cairo_stroke(c);
        }
    } else if (ch == 'd')
        for (int i = -2; i <= 2; i++)
            disk(i * .18, i % 2 * .18, .036, 0xb38c53);
    cairo_restore(c);
}
static void bridge(double u, double v, double angle) {
    cairo_save(c);
    cairo_translate(c, u, v);
    cairo_rotate(c, angle);
    line(-.34, 0, .34, 0, PAPER, .41);
    line(-.35, 0, .35, 0, GOLD, .12);
    for (int pass = 0; pass < 2; pass++)
        for (int d = -1; d <= 1; d += 2) {
            cairo_move_to(c, -.36, d * .28);
            cairo_line_to(c, -.21, d * .17);
            cairo_line_to(c, .21, d * .17);
            cairo_line_to(c, .36, d * .28);
            color(pass ? 0x10232b : PAPER);
            cairo_set_line_width(c, pass ? .105 : .18);
            cairo_stroke(c);
        }
    cairo_restore(c);
}
static void city(double a, double b, int rank) {
    if (!rank) {
        disk(a, b, .2, PAPER);
        disk(a, b, .16, INK);
        return;
    }
    double r = rank == 2 ? .78 : .58;
    disk(a, b, r, RED);
    disk(a, b, r - .05, PAPER);
    disk(a, b, r - .15, INK);
    disk(a, b, r - .23, PAPER);
    disk(a, b, r - .3, RED);
    if (rank == 2) {
        for (int i = 0; i < 10; i++) {
            double t = i * pi / 5, d = i % 2 ? .16 : .38;
            cairo_line_to(c, a + d * sin(t), b - d * cos(t));
        }
        cairo_close_path(c);
        color(PAPER);
        cairo_fill(c);
    }
}
typedef struct {
    double x, y, w, h;
} Box;
static Box obstacles[2 * LEN(sites) + LEN(routes) + LEN(labels)], names[LEN(sites)];
static int count;
static double size(int i) { return sites[i].rank == 2 ? 1.2 : sites[i].rank ? .84 : .59; }
static double sx(int i) { return x(sites[i].pos) + offsets[i][0]; }
static double sy(int i) { return y(sites[i].pos) + offsets[i][1]; }
static double overlap(Box b) {
    if (b.x - b.w < -.84 || b.x + b.w > S * (W - .5) + .84 || b.y - b.h < -.9 ||
        b.y + b.h > 1.5 * (H - 1) + .9)
        return 1e6;
    double n = 0;
    for (int j = 0; j < count; j++) {
        Box a = obstacles[j];
        n += fmax(0, b.w + a.w - fabs(a.x - b.x)) * fmax(0, b.h + a.h - fabs(a.y - b.y));
    }
    return n;
}
static int bridge_edge(const Link *e) {
    int k = e->b == e->a + 1 ? 1 : e->b - e->a == W + e->a / W % 2 ? 2 : 3;
    return rivers[e->a] & (1 << k);
}
static void layout(void) {
    for (int i = 0; i < LEN(sites); i++) {
        double r = sites[i].rank == 2 ? .86 : sites[i].rank ? .66 : .25;
        obstacles[count++] = (Box){sx(i), sy(i), r, r};
    }
    for (int i = 0; i < LEN(routes); i++)
        if (bridge_edge(routes + i)) {
            int a = routes[i].a, b = routes[i].b;
            obstacles[count++] = (Box){(x(a) + x(b)) / 2, (y(a) + y(b)) / 2, .48, .48};
        }
    for (int i = 0; i < LEN(labels); i++) {
        const Label *l = &labels[i];
        obstacles[count++] = (Box){l->x, l->y, l->size * strlen(l->name) * .58, l->size};
    }
    for (int r = 2; r >= 0; r--)
        for (int i = 0; i < LEN(sites); i++)
            if (sites[i].rank == r) {
                double em = size(i), best = 1e30;
                font(em, r == 2);
                cairo_text_extents_t e;
                cairo_text_extents(c, sites[i].name, &e);
                double w = e.width * .5 + .17, h = em * .55, a = sx(i), b = sy(i),
                       gap = r == 2 ? .9
                             : r    ? .68
                                    : .28;
                for (int k = 0; k < 64; k++) {
                    double angle = (k % 8) * pi / 4, d = gap + (k / 8) * .34, u = cos(angle),
                           v = sin(angle);
                    Box q = {a + u * (d + w), b + v * (d + h), w, h};
                    double penalty = overlap(q) * 1000 + k * .02;
                    if (penalty < best) {
                        names[i] = q;
                        best = penalty;
                    }
                }
                obstacles[count++] = names[i];
            }
}
static void legend(void) {
    cairo_save(c);
    cairo_translate(c, 0, 617.35);
    cairo_scale(c, 8, 8);
    line(0, 0, 75.45, 0, INK, .06);
    line(0, 6.74, 75.45, 6.74, INK, .03);
    text("WORLD WAR II    /    1 SEPTEMBER 1939", 8, 1, .49, 0, RED, 0);
    text("Western Europe", 8, 2.7, 1.72, 1, INK, 0);
    text("AND NORTH AFRICA", 8, 4.32, .85, 0, RED, 0);
    text("Regimental scale  /  One regiment per hex", 8, 5.65, .48, 0, INK, 0);
    line(17, .72, 17, 6.21, INK, .03);
    line(29, .72, 29, 6.21, INK, .03);
    disk(19.7, 3.7, 1.38, INK);
    disk(19.7, 3.7, 1.32, PAPER);
    for (int i = 0; i < 8; i++)
        line(19.7, 3.7, 19.7 + sin(i * pi / 4) * 1.61, 3.7 - cos(i * pi / 4) * 1.61, i ? INK : RED, .08);
    text("N", 19.7, 1.49, .53, 1, INK, 0);
    text("5 MILES", 24.9, 1.86, 1.18, 1, RED, 0);
    text("CORNER TO CORNER", 24.9, 3, .46, 0, INK, 0);
    text("4.33 mi between centers", 24.9, 3.82, .39, 0, INK, 0);
    for (int i = 0; i < 4; i++)
        line(22.33 + i * 1.25, 4.79, 23.58 + i * 1.25, 4.79, i % 2 ? RED : INK, .34);
    text("0              50           100 mi", 24.98, 5.7, .46, 0, INK, 0);
    text("MAP KEY", 32, 1, .73, 0, RED, 0);
    line(35, 1, 75.45, 1, INK, .036);
    const char *names[] = {"Open", "Forest", "Hills", "Mountains", "Peaks", "Marsh", "Desert", "Water"};
    for (int j = 0; j < 8; j++) {
        char t = "pfhmawdl"[j];
        double u = 30.5 + j * 5.66;
        hex(u, 3, .66, colors[(int)t]);
        glyph(t, u, 3);
        text(names[j], u + 2.37, 3, .51, 0, INK, 0);
    }
    const char *keys[] = {"Capital", "Major city", "Town / site", "Border",
                          "River",   "Main road",  "Bridge"};
    for (int j = 0; j < 7; j++) {
        double u = 30.6 + j * 6.45;
        if (j < 3)
            city(u, 5.4, 2 - j);
        else if (j == 3 || j == 4)
            line(u - .6, 5.7, u + .6, 5.1, j == 3 ? RED : BLUE, .15);
        else {
            line(u - .77, 5.4, u + .77, 5.4, INK, .26);
            line(u - .77, 5.4, u + .77, 5.4, GOLD, .13);
            if (j == 6) {
                cairo_save(c);
                cairo_translate(c, u, 5.4);
                cairo_scale(c, 1.7, 1.7);
                bridge(0, 0, 0);
                cairo_restore(c);
            }
        }
        text(keys[j], u + 2.78, 5.4, .52, 0, INK, 0);
    }
    text("349 × 409 HEXES    /    LAMBERT AZIMUTHAL EQUAL-AREA    /    GENERALIZED BORDERS AND ROADS",
         13, 7.32, .38, 0, INK, 0);
    text("NATURAL EARTH   /   NOAA ETOPO5   /   S. KERN, MODIS–ICDC (2000), CC BY 4.0", 64.5, 7.32, .38,
         0, INK, 0);
    cairo_restore(c);
}
static void draw(double lo, double hi) {
    double width = S * (W - .5);
    color(PAPER);
    cairo_paint(c);
    cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
    cairo_rectangle(c, .5, .5, 619, 683);
    color(INK);
    cairo_set_line_width(c, .1);
    cairo_stroke(c);
    cairo_translate(c, (620 - width) * .5, 5.1);
    lo -= 5.1;
    hi -= 5.1;
    int start = fmax(0, floor(lo / 1.5) - 2), end = fmin(H, ceil(hi / 1.5) + 2);
    cairo_save(c);
    cairo_rectangle(c, -.858, -.987, width + 1.716, 613.974);
    cairo_clip(c);
    for (int i = start * W; i < end * W; i++) {
        double a = x(i), b = y(i);
        int t = terrain[i];
        int v = (int)((((uint32_t)(i ^ 0x48a1) * 0x85ebca6bu >> 16) ^ (971u * i)) % 13) - 6;
        hex(a, b, 1, colors[t] + v * 0x10101);
        if (!roads[i])
            glyph(t, a, b);
    }
    for (int pass = 0; pass < 3; pass++)
        for (int i = start * W; i < end * W; i++)
            for (int k = 0; k < 3; k++) {
                int j = i + (k == 0 ? -W + i / W % 2 : k == 1 ? 1 : W + i / W % 2);
                if (j < 0 || j >= W * H || abs(j % W - i % W) > 1)
                    continue;
                int wet = strchr("scol", terrain[i]) != NULL, other = strchr("scol", terrain[j]) != NULL;
                int coast = wet != other, border = !wet && !other && owners[i] != owners[j],
                    river = rivers[i] & (1 << k);
                if ((pass == 0 && !coast) || (pass == 1 && !border) || (pass == 2 && !river))
                    continue;
                double a = x(i) + sin(k * pi / 3), b = y(i) - cos(k * pi / 3),
                       u = x(i) + sin((k + 1) * pi / 3), v = y(i) - cos((k + 1) * pi / 3);
                line(a, b, u, v, PAPER, pass == 2 ? .22 : .15);
                line(a, b, u, v,
                     pass == 2 ? BLUE
                     : pass    ? RED
                               : INK,
                     pass == 2 ? .121
                     : pass    ? .09
                               : .05);
            }
    for (int pass = 0; pass < 3; pass++)
        for (int i = 0; i < LEN(routes); i++) {
            int a = routes[i].a, b = routes[i].b;
            if (y(a) > hi + 3 || y(a) < lo - 3)
                continue;
            if (pass < 2)
                line(x(a), y(a), x(b), y(b), pass ? GOLD : 0x432619, pass ? .119 : .235);
            else if (bridge_edge(routes + i))
                bridge((x(a) + x(b)) / 2, (y(a) + y(b)) / 2, atan2(y(b) - y(a), x(b) - x(a)));
        }
    for (int i = 0; i < LEN(labels); i++) {
        const Label *l = labels + i;
        if (l->y < lo - 65 || l->y > hi + 65)
            continue;
        char s[256];
        snprintf(s, sizeof s, "%s", l->name);
        for (char *p = s; *p; p++)
            *p = toupper((unsigned char)*p);
        cairo_save(c);
        cairo_translate(c, l->x, l->y);
        cairo_rotate(c, l->angle * pi / 180);
        text(s, 0, 0, l->size * 1.86, 1, !strcmp(l->kind, "sea") ? 0x286174 : 0x745443, .19);
        cairo_restore(c);
    }
    for (int i = 0; i < LEN(sites); i++) {
        if (sy(i) < lo - 9 || sy(i) > hi + 9)
            continue;
        int r = sites[i].rank;
        city(sx(i), sy(i), r);
        text(sites[i].name, names[i].x, names[i].y, size(i), r == 2, r == 2 ? RED : INK, .135);
    }
    cairo_restore(c);
    cairo_rectangle(c, -.858, -.987, width + 1.716, 613.974);
    color(INK);
    cairo_set_line_width(c, .1);
    cairo_stroke(c);
    for (int k = 0; k < 2; k++) {
        char num[4];
        for (int i = 0; i < W; i++) {
            snprintf(num, sizeof num, "%03d", i + 1);
            text(num, i * S, k ? 614.4 : -2.4, .67, 0, INK, 0);
        }
        for (int i = start; i < end; i++) {
            snprintf(num, sizeof num, "%03d", i + 1);
            text(num, k ? width + 2.7 : -2.7, i * 1.5, .81, 0, INK, 0);
        }
    }
    if (hi >= 617)
        legend();
}
int main(int argc, char **argv) {
    int scale = argc > 1 ? atoi(argv[1]) : 32;
    if (scale < 1 || scale > 48)
        return 2;
    FILE *out = fopen(argc > 2 ? argv[2] : "dist/Western-Front-print.jpg", "wb");
    if (!out) {
        perror("JPEG");
        return 1;
    }
    int w = 620 * scale, h = 684 * scale;
    struct jpeg_compress_struct enc = {0};
    struct jpeg_error_mgr err;
    enc.err = jpeg_std_error(&err);
    jpeg_create_compress(&enc);
    jpeg_stdio_dest(&enc, out);
    enc.image_width = w;
    enc.image_height = h;
    enc.input_components = 3;
    enc.in_color_space = JCS_RGB;
    jpeg_set_defaults(&enc);
    jpeg_set_quality(&enc, 94, 1);
    enc.comp_info[0].h_samp_factor = enc.comp_info[0].v_samp_factor = 1;
    jpeg_start_compress(&enc, TRUE);
    unsigned char *line = malloc(w * 3);
    if (!line)
        return 1;
    for (int row = 0; row < h; row += 512) {
        int n = h - row < 512 ? h - row : 512;
        cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, n);
        c = cairo_create(surface);
        cairo_font_options_t *fo = cairo_font_options_create();
        cairo_font_options_set_hint_metrics(fo, CAIRO_HINT_METRICS_OFF);
        cairo_set_font_options(c, fo);
        cairo_font_options_destroy(fo);
        cairo_translate(c, 0, -row);
        cairo_scale(c, scale, scale);
        if (!row)
            layout();
        draw((double)row / scale, (double)(row + n) / scale);
        if (cairo_status(c) != CAIRO_STATUS_SUCCESS) {
            fprintf(stderr, "%s\n", cairo_status_to_string(cairo_status(c)));
            return 1;
        }
        cairo_surface_flush(surface);
        for (int j = 0; j < n; j++) {
            const uint32_t *pixels = (const uint32_t *)(cairo_image_surface_get_data(surface) +
                                                        j * cairo_image_surface_get_stride(surface));
            for (int i = 0; i < w; i++) {
                line[3 * i] = pixels[i] >> 16;
                line[3 * i + 1] = pixels[i] >> 8;
                line[3 * i + 2] = pixels[i];
            }
            jpeg_write_scanlines(&enc, &line, 1);
        }
        cairo_destroy(c);
        cairo_surface_destroy(surface);
    }
    jpeg_finish_compress(&enc);
    jpeg_destroy_compress(&enc);
    free(line);
    printf("Wrote %d by %d pixels\n", w, h);
    return fclose(out) != 0;
}
