// Densify projected lines and walk shared corners of the honeycomb.
enum { VW = W * 2 + 4, NV = VW * (H * 3 + 5), MAX_EDGES = N * 3 };
typedef struct {
    int a, b;
    char name[156];
} Edge;
static Edge streams[32000], paths[32000];
static int nstreams, npaths, stream_id[N][6], road_id[N][6];
static const int vx[] = {0, 1, 1, 0, -1, -1}, vy[] = {-2, -1, 1, 2, 1, -1};
static int vertex(int p, int k) {
    return (3 * (p / W) + 2 + vy[k]) * VW + 2 * (p % W) + p / W % 2 + vx[k] + 2;
}
static Point vertex_point(int v) {
    return (Point){X0 + (v % VW - 2) * dx * .5, Y0 - (v / VW - 2) * R * .5};
}
typedef struct {
    int other, i, j;
} Arc;
static Arc arcs[NV][3];
static void attach(int v, int b, int p) {
    for (int k = 0; k < 3; k++) {
        Arc *a = &arcs[v][k];
        if (a->other == b + 1) {
            a->j = p;
            return;
        }
        if (!a->other) {
            *a = (Arc){b + 1, p, -1};
            return;
        }
    }
    require(0, "invalid hex vertex");
}
static int closest_corner(Point p) {
    int at = nearest(p);
    if (at < 0)
        return -1;
    int best = -1;
    double d = R * R;
    for (int i = 0; i < 6; i++) {
        int v = vertex(at, i);
        double t = distance2(vertex_point(v), p);
        if (t <= d) {
            best = v;
            d = t;
        }
    }
    return best;
}
static int edge_direction(int i, int j) {
    for (int k = 0; k < 6; k++)
        if (neighbor(i, k) == j)
            return k;
    require(0, "nonadjacent edge");
    return -1;
}
static void stream(const Arc *a, const char *name) {
    if (a->j < 0 || water(a->i) || water(a->j))
        return;
    int p = a->i, b = a->j, k = edge_direction(p, b);
    if (!stream_id[p][k]) {
        require(nstreams < LEN(streams), "river capacity");
        stream_id[b][(k + 3) % 6] = stream_id[p][k] = ++nstreams;
    }
    Edge *e = &streams[stream_id[p][k] - 1];
    e->a = p;
    e->b = b;
    snprintf(e->name, sizeof e->name, "%s", name);
}
static double deviation(Point p, const Point *line, int n) {
    double best = 1e10;
    for (int i = 1; i < n; i++) {
        Point a = line[i - 1], b = line[i];
        double d = distance2(a, b);
        if (!d)
            continue;
        double t = fmax(0, fmin(1, ((p.x - a.x) * (b.x - a.x) + (p.y - a.y) * (b.y - a.y)) / d));
        double q = distance2(p, (Point){a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)});
        if (q < best)
            best = q;
    }
    return sqrt(best);
}
static void link_corners(int a, int b, const Point *line, int n, const char *name) {
    Arc path[3], best[3];
    int length = 4;
    double score = 1e30;
    for (int k = 0; k < 3; k++)
        if (arcs[a][k].other == b + 1) {
            stream(&arcs[a][k], name);
            return;
        }
    for (int j = 0; j < 27; j++) {
        int p = a, indices = j;
        for (int m = 0; m < 3; m++) {
            path[m] = arcs[p][indices % 3];
            indices /= 3;
            p = path[m].other - 1;
            if (p < 0 || p == a)
                break;
            if (p == b) {
                if (m + 1 > length)
                    break;
                double cost = 0;
                for (int z = 0; z < m; z++)
                    cost += deviation(vertex_point(path[z].other - 1), line, n);
                if (m + 1 < length || cost < score) {
                    length = m + 1;
                    score = cost;
                    memcpy(best, path, length * sizeof *path);
                }
                break;
            }
        }
    }
    if (length < 4)
        for (int k = 0; k < length; k++)
            stream(&best[k], name);
}
static void trace(Point *line, int n, const char *name) {
    int count = 0;
    static int ids[NV];
    for (int i = 0; i < n; i++)
        line[i] = project(line[i]);
    for (int i = 1; i < n; i++) {
        Point a = line[i - 1], b = line[i];
        int steps = (int)ceil(sqrt(distance2(a, b)) / 1.3);
        for (int j = i == 1 ? 0 : 1; j <= steps && steps; j++) {
            double t = (double)j / steps;
            int v = closest_corner((Point){a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)});
            if (v < 0)
                continue;
            for (int k = 1; k <= count && k <= 8; k++)
                if (ids[count - k] == v) {
                    count -= k;
                    break;
                }
            require(count < NV, "river trace");
            ids[count++] = v;
        }
    }
    for (int i = 1; i < count; i++)
        link_corners(ids[i - 1], ids[i], line, n, name);
}
static void local_river(const char *name, const char *path) {
    for (int i = 0; i < nstreams; i++)
        if (!strcmp(streams[i].name, name))
            return;
    Point pts[128];
    int n = coords(path, pts);
    trace(pts, n, name);
}
static void waterways(void) {
    for (int p = 0; p < N; p++)
        for (int k = 0; k < 6; k++) {
            int a = vertex(p, k), b = vertex(p, (k + 1) % 6);
            attach(a, b, p);
            attach(b, a, p);
        }
    Shape s = open_layer("rivers_lake_centerlines");
    while (next_shape(&s)) {
        char name[128], token[132];
        const char *f = field(&s, "name_en");
        if (!*f)
            f = field(&s, "name");
        if (!*f || strstr(f, "Canal") || strlen(f) >= sizeof name)
            continue;
        strcpy(name, f);
        snprintf(token, sizeof token, "|%s|", name);
        if (atoi(field(&s, "scalerank")) > 6 &&
            !strstr("|Severn|Trent|Meuse|Scheldt|Moselle|Main|Weser|Somme|Marne|Saar|Ems|Yonne|Doubs|"
                    "Saône|Aisne|Oise|Sambre|Seine|Rhine|Lek|IJssel|Waal|Ruhr|Neckar|Thames|Sarthe|Avon|"
                    "Isar|Po|Ebro|Tiber|Douro|Tagus|Dordogne|Garonne|Guadalquivir|Guadiana|Arno|Adige|"
                    "Loire|Danube|Rhône|",
                    token))
            continue;
        Point *line = malloc((size_t)s.n * sizeof *line);
        require(line != NULL, "river allocation");
        for (int k = 0; k < s.parts; k++) {
            int first = start(&s, k), end = start(&s, k + 1);
            for (int j = first; j < end; j++)
                line[j - first] = point(s.points + 16 * j);
            if (end > first + 1)
                trace(line, end - first, name);
        }
        free(line);
    }
    close_layer(&s);
}
