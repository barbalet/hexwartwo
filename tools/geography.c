// Host-side build of the five-mile Western Front atlas.
#include "natural_earth.h"
#include "projection.h"
#include <limits.h>
#define LEN(a) ((int)(sizeof(a) / sizeof(*(a))))
static const char codes[][4] = {"",    "AND", "BEL", "BOH", "CHE", "DEU", "DZA", "ESP",
                                "FRA", "GBR", "GGY", "GIB", "HUN", "IRL", "ITA", "JEY",
                                "LAK", "LBY", "LIE", "LUX", "MAR", "MCO", "MLT", "NLD",
                                "POL", "PRT", "SMR", "SRM", "SVK", "TAN", "TUN", "YUG"};
static const char *countries[] = {"Sea",
                                  "Andorra",
                                  "Belgium",
                                  "Protectorate of Bohemia and Moravia",
                                  "Switzerland",
                                  "Germany",
                                  "French Algeria",
                                  "Spain",
                                  "France",
                                  "United Kingdom",
                                  "Guernsey",
                                  "Gibraltar (UK)",
                                  "Hungary",
                                  "Ireland",
                                  "Italy",
                                  "Jersey",
                                  "Lake",
                                  "Italian Libya",
                                  "Liechtenstein",
                                  "Luxembourg",
                                  "French Morocco",
                                  "Monaco",
                                  "Malta (UK)",
                                  "Netherlands",
                                  "Poland",
                                  "Portugal",
                                  "San Marino",
                                  "Spanish Morocco",
                                  "Slovakia",
                                  "Tangier International Zone",
                                  "Tunisia (French protectorate)",
                                  "Yugoslavia"};
static char code(const char *s) {
    if (!strcmp(s, "AUT") || !strcmp(s, "CZE"))
        s = "DEU";
    if (!strcmp(s, "BIH") || !strcmp(s, "HRV") || !strcmp(s, "SVN"))
        s = "YUG";
    if (!strcmp(s, "SMR") || !strcmp(s, "VAT"))
        s = "ITA";
    for (int i = 0; i < LEN(codes); i++)
        if (!strcmp(s, codes[i]))
            return 'A' + i;
    return 0;
}
static char owners[N + 1], terrain[N + 1], samples[N][7];
static Point pos[N][7];
static double height[N];
static int water(int p) { return strchr("scol", terrain[p]) != NULL; }
static int coords(const char *s, Point *out) {
    int n = 0, k;
    while (*s && n < 128 && sscanf(s, "%lf,%lf%n", &out[n].x, &out[n].y, &k) == 2) {
        s += k;
        n++;
    }
    return n;
}
static void pin(const char *key, const char *path) {
    Point v[128];
    int n = coords(path, v);
    for (int i = 0; i < n; i++) {
        int p = nearest(project(v[i]));
        require(p >= 0, key);
        owners[p] = !strcmp(key, "SMR") ? 'A' + 26 : code(key);
    }
}
static int inside(Point p, const Point *v, int n) {
    int parity = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        Point a = v[i], b = v[j];
        if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (b.x - a.x) * (p.y - a.y) / (b.y - a.y))
            parity ^= 1;
    }
    return parity;
}
static void paint(const char *key, const char *from, const char *path) {
    Point v[128];
    int n = coords(path, v);
    for (int i = 0; i < N; i++)
        if (owners[i] != 'A' && strstr(from, codes[owners[i] - 'A']) && inside(pos[i][0], v, n))
            owners[i] = code(key);
}
static void area(char t, const char *path) {
    Point v[128];
    int n = coords(path, v);
    for (int i = 0; i < N; i++)
        if ((t != 'f' || height[i] < 1050) && inside(pos[i][0], v, n))
            terrain[i] = t;
}

// Index polygon edges in latitude bands. Even-odd filling includes holes.
enum { BANDS = 3000 };
typedef struct {
    Point a, b;
    int prev;
} Segment;
static int band(double lat) { return (int)fmax(0, fmin(BANDS - 1, (lat - 28) * 100)); }
static void polygons(int lakes) {
    Shape s = open_layer(lakes ? "lakes" : "admin_0_countries");
    int cap = 4096;
    Segment *edges = malloc(cap * sizeof *edges);
    require(edges != NULL, "polygon allocation");
    while (next_shape(&s)) {
        const char *raw = lakes ? "LAK" : field(&s, "ADM0_A3");
        char id = code(raw);
        // Count individual jurisdictions before combining them into 1939 states.
        if (!strcmp(raw, "HRV"))
            id = '1';
        if (!strcmp(raw, "SVN"))
            id = '2';
        if (!strcmp(raw, "BIH"))
            id = '3';
        if (!strcmp(raw, "AUT"))
            id = '4';
        if (!strcmp(raw, "CZE"))
            id = '5';
        if (!id)
            continue;
        if (lakes) {
            int year = atoi(field(&s, "year"));
            if (year > 1939 || (year < 0 && !strcmp(field(&s, "featurecla"), "Reservoir")))
                continue;
        }
        int heads[BANDS], count = 0;
        memset(heads, -1, sizeof heads);
        for (int k = 0; k < s.parts; k++) {
            int first = start(&s, k), end = start(&s, k + 1);
            for (int j = first + 1; j < end; j++) {
                Point a = point(s.points + 16 * (j - 1)), b = point(s.points + 16 * j);
                if (a.y > b.y) {
                    Point tmp = a;
                    a = b;
                    b = tmp;
                }
                if (b.y < 28 || a.y > 58)
                    continue;
                for (int z = band(a.y); z <= band(b.y); z++) {
                    if (count == cap) {
                        cap *= 2;
                        edges = realloc(edges, cap * sizeof *edges);
                        require(edges != NULL, "polygon allocation");
                    }
                    edges[count] = (Segment){a, b, heads[z]};
                    heads[z] = count++;
                }
            }
        }
        for (int i = 0; i < N; i++) {
            Point m = pos[i][0];
            if (m.x < s.lo.x - .07 || m.x > s.hi.x + .07 || m.y < s.lo.y - .04 || m.y > s.hi.y + .04)
                continue;
            int hits = 0;
            for (int j = 0; j < 7; j++) {
                Point p = pos[i][j];
                int parity = 0;
                for (int e = heads[band(p.y)]; e >= 0; e = edges[e].prev) {
                    Point a = edges[e].a, b = edges[e].b;
                    if (a.y <= p.y && b.y > p.y && p.x < a.x + (b.x - a.x) * (p.y - a.y) / (b.y - a.y))
                        parity ^= 1;
                }
                if (parity) {
                    if (lakes)
                        hits++;
                    else
                        samples[i][j] = id;
                }
            }
            if (hits >= 3)
                owners[i] = id;
        }
    }
    free(edges);
    close_layer(&s);
}
static void boundaries(void) {
    for (int i = 0; i < N; i++) {
        Point a = center(i);
        pos[i][0] = inverse(a);
        for (int j = 0; j < 6; j++) {
            double angle = 60 * j * deg;
            pos[i][j + 1] = inverse((Point){a.x + .63 * R * cos(angle), a.y + .63 * R * sin(angle)});
        }
    }
    polygons(0);
    for (int i = 0; i < N; i++) {
        int land = 0, most = 0;
        for (int j = 0; j < 7; j++)
            if (samples[i][j]) {
                int n = 0;
                land++;
                for (int k = 0; k < 7; k++)
                    n += samples[i][j] == samples[i][k];
                if (n > most) {
                    most = n;
                    owners[i] = samples[i][j];
                }
            }
        if (land < 4)
            owners[i] = 'A';
        if (owners[i] >= '1' && owners[i] <= '3')
            owners[i] = code("YUG");
        if (owners[i] == '4' || owners[i] == '5')
            owners[i] = code("DEU");
    }
    polygons(1);
}
static void relief(const char *filename) {
    Bytes dem = load(filename), forest = load(".build/geo/forest.nc"),
          noise = load("tools/forest-noise.f32");
    require(dem.size == 4320 * 2160 * 2 && noise.size == N * 4, "unexpected input raster size");
    // Published 2000 MODIS fv0.02 file, classic netCDF. Validate the field
    // and its dimensions before using its big-endian directory offset.
    require(forest.size > 4096 && !memcmp(forest.data, "CDF\1", 4) &&
                !memcmp(forest.data + 3752, "forestcoverfraction", 19) && big(forest.data + 4080) == 1 &&
                big(forest.data + 4084) == 720 * 360,
            "unexpected forest layer");
    uint32_t off = big(forest.data + 4088);
    require(off + 720ull * 360 <= forest.size, "truncated forest raster");
    for (int i = 0; i < N; i++) {
        int z[7];
        for (int j = 0; j < 7; j++) {
            Point p = pos[i][j];
            int k = (int)nearbyint((90 - p.y) * 12) * 4320 + ((int)nearbyint(p.x * 12) + 4320) % 4320;
            int16_t v;
            memcpy(&v, dem.data + k * 2, 2);
            int n = j;
            while (n > 0 && z[n - 1] > v) {
                z[n] = z[n - 1];
                n--;
            }
            z[n] = v;
        }
        double h = height[i] = (z[4] + z[5]) * .5, range = z[6] - z[0];
        double lon = pos[i][0].x, lat = pos[i][0].y;
        double x = (lon + 180) * 2 - .5, y = (lat + 90) * 2 - .5;
        float variation;
        memcpy(&variation, noise.data + 4 * i, 4);
        double cover = variation;
        for (int a = (int)x; a <= (int)x + 1; a++)
            for (int b = (int)y; b <= (int)y + 1; b++) {
                int v = forest.data[off + b * 720 + a];
                if (v <= 100)
                    cover += v * (1 - fabs(x - a)) * (1 - fabs(y - b));
            }
        int threshold = owners[i] == code("IRL")   ? 42
                        : owners[i] == code("GBR") ? 41
                        : owners[i] == code("DEU") ? 36
                                                   : 32;
        char t = h >= 420 || (range > 395 && h > 160) ? 'h' : 'p';
        if (cover > threshold && h < 1050 && range < 530)
            t = 'f';
        if (h >= 1300 || (h >= 725 && range > 470))
            t = 'm';
        if (h >= 1975)
            t = 'a';
        if ((lat < 34.4 && lon > -2 && h < 775) || (lat < 32.7 && lon > -7 && h < 1250) ||
            (lon > 9 && lat < 33.7 && h < 745))
            t = 'd';
        terrain[i] = t;
    }
    free(forest.data);
    free(dem.data);
    free(noise.data);
}
static void coast(void) {
    for (int i = 0; i < N; i++)
        if (owners[i] == code("LAK"))
            terrain[i] = 'l';
        else if (owners[i] == 'A') {
            terrain[i] = height[i] < -240 ? 'o' : 's';
            for (int k = 0; k < 6; k++) {
                int b = neighbor(i, k);
                if (b >= 0 && owners[b] != 'A' && owners[b] != code("LAK"))
                    terrain[i] = 'c';
            }
        }
}
#include "waterways.h"

#include "network.h"

#include "atlas_output.h"

#include "period.inc"
int main(int argc, char **argv) {
    projection();
    boundaries();
    period_borders();
    relief(argc > 1 ? argv[1] : ".cache/ETOPO5.DOS");
    terrain_overrides();
    coast();
    waterways();
    local_courses();
    towns();
    highways();
    output();
    return 0;
}
