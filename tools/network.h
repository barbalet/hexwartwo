// Resolve places to legal cells, then route the corridors in file order.
typedef struct {
    char name[96], state;
    int rank, p;
    Point xy, offset;
} Place;
static Place places[1500], sites[1500];
static int nsites;
static int lookup(const char *name) {
    for (int i = 0; i < nsites; i++)
        if (!strcmp(sites[i].name, name))
            return sites[i].p;
    fprintf(stderr, "Missing road stop %s\n", name);
    exit(1);
}
static Point find_place(const char *code, const char *name) {
    static struct {
        char code[8], name[128];
        Point p;
    } gaz[4096];
    static int n;
    if (!n) {
        Shape s = open_layer("populated_places");
        while (next_shape(&s)) {
            require(n < LEN(gaz), "gazetteer capacity");
            snprintf(gaz[n].code, sizeof gaz[n].code, "%.3s", field(&s, "ADM0_A3"));
            snprintf(gaz[n].name, sizeof gaz[n].name, "%.127s", field(&s, "NAME"));
            gaz[n++].p = s.lo;
        }
        close_layer(&s);
    }
    for (int i = n - 1; i >= 0; i--)
        if (!strcmp(gaz[i].code, code) && !strcmp(gaz[i].name, name))
            return gaz[i].p;
    fprintf(stderr, "Missing Natural Earth site %s %s\n", code, name);
    exit(1);
}
// Rectangular minimum-cost assignment. Each candidate hex has four slots
// with progressively larger sharing penalties.
static void assign(int *group, int n) {
    static int cells[N], parent[4 * N + 1], match[4 * N + 1];
    static double dual[4 * N + 1], slack[4 * N + 1], price[1501];
    static unsigned char seen[4 * N + 1];
    const double extra[] = {0, .39, .88, 1.72};
    int count = 0;
    for (int p = 0; p < N; p++)
        if (owners[p] == places[group[0]].state)
            cells[count++] = p;
    int m = 4 * count;
    require(m >= n, places[group[0]].name);
    memset(match, 0, (m + 1) * sizeof *match);
    memset(dual, 0, (m + 1) * sizeof *dual);
    memset(price, 0, sizeof price);
    for (int a = 1; a <= n; a++) {
        match[0] = a;
        int at = 0;
        memset(seen, 0, m + 1);
        for (int j = 1; j <= m; j++)
            slack[j] = 1e30;
        do {
            seen[at] = 1;
            int i = match[at], next = 0;
            Place *t = places + group[i - 1];
            double best = 1e30;
            for (int j = 1; j <= m; j++)
                if (!seen[j]) {
                    int p = cells[(j - 1) % count];
                    double cost = distance2(t->xy, center(p)) / sq(dx) * (1 + t->rank * .55) +
                                  extra[(j - 1) / count] - price[i] - dual[j];
                    if (cost < slack[j]) {
                        slack[j] = cost;
                        parent[j] = at;
                    }
                    if (slack[j] < best) {
                        best = slack[j];
                        next = j;
                    }
                }
            for (int j = 0; j <= m; j++)
                if (seen[j]) {
                    price[match[j]] += best;
                    dual[j] -= best;
                } else
                    slack[j] -= best;
            at = next;
        } while (match[at]);
        do {
            int k = parent[at];
            match[at] = match[k];
            at = k;
        } while (at);
    }
    for (int j = 1; j <= m; j++)
        if (match[j])
            places[group[match[j] - 1]].p = cells[(j - 1) % count];
}
static void position_group(Place *v, int n) {
    if (n < 2)
        return;
    double best = 1e30;
    for (int a = 0; a * n < 48; a++) {
        Point slots[4];
        int perm[4];
        for (int i = 0; i < n; i++) {
            double angle = (360. * i / n + 7.5 * a) * deg;
            slots[i] = (Point){.51 * cos(angle), .51 * sin(angle)};
        }
        for (int mask = 0; mask < (1 << (2 * n)); mask++) {
            int bits = 0;
            double score = 0;
            for (int j = 0; j < n; j++) {
                int k = perm[j] = (mask >> (2 * j)) & 3;
                if (k >= n || (bits & (1 << k)))
                    break;
                bits |= 1 << k;
                Point p = center(v[j].p);
                score +=
                    sqrt(distance2(slots[k], (Point){(v[j].xy.x - p.x) / R, (p.y - v[j].xy.y) / R}));
            }
            if (bits == (1 << n) - 1 && score < best) {
                best = score;
                for (int j = 0; j < n; j++)
                    v[j].offset = slots[perm[j]];
            }
        }
    }
}
static void towns(void) {
    char line[16384];
    FILE *in = fopen("tools/places.txt", "r");
    require(in != NULL, "places");
    while (fgets(line, sizeof line, in)) {
        if (*line == '#' || *line == '\n')
            continue;
        char *state = strtok(line, " "), *region = strtok(NULL, " ");
        require(state && region, "place record");
        for (char *s = strtok(NULL, "|\r\n"); s; s = strtok(NULL, "|\r\n")) {
            require(nsites < LEN(places), "town capacity");
            Place *p = &places[nsites++];
            p->rank = *s == '*' ? 2 : *s == '+';
            if (p->rank)
                s++;
            p->state = !strcmp(state, "SMR") ? 'A' + 26 : code(state);
            char *label = strchr(s, '=');
            if (label)
                *label++ = 0;
            char *loc = strchr(s, '@');
            Point geo;
            if (loc) {
                *loc++ = 0;
                require(sscanf(loc, "%lf,%lf", &geo.x, &geo.y) == 2, loc);
            } else
                geo = find_place(region, s);
            if (!strcmp(s, "Bristol"))
                geo = (Point){-2.67, 51.48};
            if (!strcmp(s, "Southampton"))
                geo = (Point){-1.32, 50.85};
            if (!strcmp(s, "Tunis"))
                geo = (Point){10.26, 36.79};
            p->xy = project(geo);
            snprintf(p->name, sizeof p->name, "%s", label ? label : s);
        }
    }
    fclose(in);
    int done[256] = {0}, count = 0;
    for (int i = 0; i < nsites; i++) {
        unsigned char state = places[i].state;
        if (done[state])
            continue;
        done[state] = 1;
        int group[1500], n = 0;
        for (int j = i; j < nsites; j++)
            if (places[j].state == state)
                group[n++] = j;
        assign(group, n);
        for (int j = 0; j < n; j++) {
            int p = places[group[j]].p;
            if (p < 0)
                continue;
            int start = count;
            for (int r = 2; r >= 0; r--)
                for (int k = j; k < n; k++) {
                    Place *v = places + group[k];
                    if (v->p != p || v->rank != r)
                        continue;
                    sites[count++] = *v;
                    v->p = -1;
                }
            position_group(sites + start, count - start);
        }
    }
    require(count == nsites, "town assignment");
}
static double dist[N];
static int heap[N], slot[N], used, prev[N];
static int less(int a, int b) { return dist[a] < dist[b] || (dist[a] == dist[b] && a < b); }
static void set(int i, int p) {
    slot[p] = i;
    heap[i] = p;
}
static void push(int p) {
    int i = slot[p] < 0 ? used++ : slot[p];
    while (i && less(p, heap[(i - 1) / 2])) {
        set(i, heap[(i - 1) / 2]);
        i = (i - 1) / 2;
    }
    set(i, p);
}
static int pop(void) {
    int top = heap[0], p = heap[--used], i = 0;
    slot[top] = -2;
    if (!used)
        return top;
    while (i * 2 + 1 < used) {
        int j = i * 2 + 1;
        if (j + 1 < used && less(heap[j + 1], heap[j]))
            j++;
        if (!less(heap[j], p))
            break;
        set(i, heap[j]);
        i = j;
    }
    set(i, p);
    return top;
}
static Point units(int p) {
    Point a = center(p);
    return (Point){a.x / dx, a.y / dx};
}
// Match the corridor specification's lexicographic tie break on edge lists.
static int prefer(int a, int b, int end, int source) {
    static int u[N], v[N];
    int i = 0, j = 0;
    for (int p = a; p != source; p = prev[p])
        u[i++] = p;
    for (int p = b; p != source; p = prev[p])
        v[j++] = p;
    while (i && j && u[i - 1] == v[j - 1]) {
        i--;
        j--;
    }
    return (i ? u[i - 1] : end) < (j ? v[j - 1] : end);
}
static void route(const char *origin, const char *destination) {
    int a = lookup(origin), b = lookup(destination);
    if (a == b)
        return;
    Point s = units(a), t = units(b);
    double x = t.x - s.x, y = t.y - s.y, len = hypot(x, y);
    used = 0;
    memset(slot, -1, sizeof slot);
    dist[a] = 0;
    push(a);
    while (used) {
        int p = pop();
        if (p == b)
            break;
        for (int k = 0; k < 6; k++) {
            int q = neighbor(p, k);
            if (q < 0 || water(q) || slot[q] == -2)
                continue;
            Point v = units(q);
            double dev = fabs(x * (v.y - s.y) - y * (v.x - s.x)) / len;
            char c = terrain[q];
            double extra = c == 'a' ? 1.9 : c == 'm' ? .63 : c == 'w' ? .7 : c == 'h' ? .18 : 0;
            if (owners[q] != owners[a] && owners[q] != owners[b])
                extra += 1.4;
            if (road_id[p][k])
                extra -= .19;
            double d = dist[p] + 1 + dev * .49 + extra;
            if (slot[q] < 0 || d < dist[q] || (d == dist[q] && prefer(p, prev[q], q, a))) {
                dist[q] = d;
                prev[q] = p;
                push(q);
            }
        }
    }
    if (slot[b] != -2) {
        fprintf(stderr, "No road from %s to %s\n", origin, destination);
        exit(1);
    }
    int n = 0;
    for (int p = b; p != a; p = prev[p])
        heap[n++] = p;
    require(n < len * 1.55 + 1.7, destination);
    for (int p = a; n;) {
        int q = heap[--n], k = edge_direction(p, q);
        if (!road_id[p][k]) {
            require(npaths < LEN(paths), "road capacity");
            Edge *e = paths + npaths;
            e->a = p < q ? p : q;
            e->b = p < q ? q : p;
            snprintf(e->name, sizeof e->name, "%s – %s", origin, destination);
            road_id[q][(k + 3) % 6] = road_id[p][k] = ++npaths;
        }
        p = q;
    }
}
static void highways(void) {
    FILE *f = fopen("tools/routes.txt", "r");
    require(f != NULL, "routes");
    char line[8192];
    while (fgets(line, sizeof line, f))
        if (*line != '#') {
            char *a = strtok(line, "|\r\n");
            while (a) {
                char *b = strtok(NULL, "|\r\n");
                if (b)
                    route(a, b);
                a = b;
            }
        }
    fclose(f);
}
