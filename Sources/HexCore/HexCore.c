#include "HexCore.h"
#include <stddef.h>
#ifdef __wasm__
/* Freestanding wasm32 build. Clang lowers struct assignments to these. */
void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *a = dst;
    const unsigned char *b = src;
    while (n--)
        *a++ = *b++;
    return dst;
}
void *memset(void *dst, int v, size_t n) {
    unsigned char *a = dst;
    while (n--)
        *a++ = (unsigned char)v;
    return dst;
}
#else
#include <string.h>
#include <stdlib.h>
#endif

enum {
    W = 349,
    H = 409,
    N = W * H,
    MAX_UNITS = 180,
    MAX_GOALS = 20,
    MAX_BROKEN = 426,
    MAX_ORDERS = 132,
    MAX_ROUTE = 900,
    REPORTS = 10,
    LENGTH = 136,
    INF = 1000000
};
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define VALID(i, n) ((unsigned)(i) < (unsigned)(n))
#define CELL(x, y) ((y) * W + (x))
typedef struct {
    int pos, rank;
    const char *name;
} Site;
#include "map.inc"
const char *hw_map_owners(void) { return owners; }
const char *hw_map_terrain(void) { return terrain; }

// A shared map and legend symbol. The two halves of the broken deck slope
// into the gap, with abutments on both banks and water below.
const unsigned char *hw_broken_icon(void) {
    static unsigned char pixels[96 * 96 * 4];
    if (pixels[(48 * 96 + 48) * 4 + 3])
        return pixels;
    for (int y = 0; y < 96; y++)
        for (int x = 0; x < 96; x++) {
            int a = x < 48 ? 47 - x : x - 48;
            int b = y < 48 ? 47 - y : y - 48;
            int limit = b * 100 + a * 58;
            if (a > 40 || limit > 4700)
                continue;
            unsigned color = 0x263636;
            if (a <= 38 && limit <= 4420)
                color = 0xfff6d9;
            if (a <= 34 && limit <= 3960) {
                color = 0xa62923;
                int deck = a > 22 ? 36 : 36 + (22 - a) * 3 / 4;
                if ((a >= 7 && y >= deck && y < deck + 9) ||
                    (a >= 22 && a <= 28 && y >= 30 && y <= 57))
                    color = 0xfff8e1;
                int wave = 62 + (a % 22 < 11 ? a % 22 : 21 - a % 22) / 3;
                if (a <= 27 && y >= wave && y < wave + 6)
                    color = 0x98e7ef;
                if ((a <= 2 && y >= 17 && y <= 30) ||
                    (a >= 7 && a <= 16 && y + a >= 35 && y + a <= 40))
                    color = 0xffcf61;
            }
            unsigned char *p = pixels + 4 * (y * 96 + x);
            p[0] = color >> 16;
            p[1] = color >> 8;
            p[2] = color;
            p[3] = 255;
        }
    return pixels;
}

int hw_map_bytes(unsigned char *dst, int capacity) {
    if (dst && capacity >= N * 4)
        for (int p = 0; p < N; p++) {
            dst[p * 4] = (unsigned char)terrain[p];
            dst[p * 4 + 1] = (unsigned char)owners[p];
            dst[p * 4 + 2] = roads[p];
            dst[p * 4 + 3] = rivers[p];
        }
    return N * 4;
}
int hw_columns(void) { return W; }
int hw_rows(void) { return H; }
int hw_terrain(int i) { return VALID(i, N) ? terrain[i] : 0; }
const char *hw_country(int i) { return VALID(i, N) ? countries[owners[i] - 65] : ""; }
int hw_roads(int i) { return VALID(i, N) ? roads[i] : 0; }
int hw_rivers(int i) { return VALID(i, N) ? rivers[i] : 0; }
int hw_sites(void) { return COUNT(sites); }
int hw_site_hex(int i) { return VALID(i, COUNT(sites)) ? sites[i].pos : -1; }
int hw_site_rank(int i) { return VALID(i, COUNT(sites)) ? sites[i].rank : -1; }
const char *hw_site_name(int i) { return VALID(i, COUNT(sites)) ? sites[i].name : ""; }
int hw_neighbor(int i, int k) {
    if (!VALID(i, N) || !VALID(k, 6))
        return -1;
    int odd = (i / W) & 1;
    int offsets[] = {-W + odd, 1, W + odd, W + odd - 1, -1, -W + odd - 1};
    int j = i + offsets[k];
    if (!VALID(j, N) || j % W - i % W > 1 || i % W - j % W > 1)
        return -1;
    return j;
}
static int direction(int a, int b) {
    if (!VALID(b, N))
        return -1;
    for (int k = 0; k < 6; k++)
        if (hw_neighbor(a, k) == b)
            return k;
    return -1;
}
static int same(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int named(const char *name) {
    for (int i = 0; i < COUNT(sites); i++)
        if (same(sites[i].name, name))
            return sites[i].pos;
    return -1;
}
const char *hw_place(int pos) {
    for (int i = 0; i < COUNT(sites); i++)
        if (sites[i].pos == pos)
            return sites[i].name;
    return "";
}
static int sea(int p) { return terrain[p] == 's' || terrain[p] == 'o' || terrain[p] == 'c'; }
static int wet(int p) { return sea(p) || terrain[p] == 'l'; }

typedef struct {
    const char *command, *name, *badge;
} Group;
enum {
    LAST_SHORT_GROUP = 9,
#define ARMY(key, hq, name, badge) key,
#include "WestGroups.def"
#undef ARMY
};
static const Group groups[] = {
    {"Army Group C · First Army", "Saarlouis sector", "SL"},
    {"Army Group C · First Army", "Saarbrücken sector", "SB"},
    {"Army Group C · First Army", "Palatinate sector", "PF"},
    {"Army Group 2", "Third Army", "3A"},
    {"Army Group 2", "Fourth Army", "4A"},
    {"Army Group 2", "Fifth Army", "5A"},
    {"U.S. Army", "9th Infantry Division", "9I"},
    {"U.S. VII Corps", "101st Airborne Division", "101"},
    {"German Seventh Army", "17th SS Panzergrenadier Division", "17"},
    {"German Seventh Army", "6th Parachute Regiment", "6P"},
#define ARMY(key, hq, name, badge) {hq, name, badge},
#include "WestGroups.def"
#undef ARMY
};
static const char *const roles[] = {"Infantry", "Cavalry", "Armor", "Parachute", "Glider", "Motorized"};
const char *hw_role_name(int r) { return VALID(r, COUNT(roles)) ? roles[r] : ""; }
const char *hw_group_name(int f) { return VALID(f, COUNT(groups)) ? groups[f].name : ""; }
const char *hw_command(int f) { return VALID(f, COUNT(groups)) ? groups[f].command : ""; }
const char *hw_badge(int f) { return VALID(f, COUNT(groups)) ? groups[f].badge : ""; }

typedef struct {
    const char *name;
    int x, y, group, role, target; /* target < 0 for a player regiment */
} Deployment;
#include "WestRoster.inc"
_Static_assert(COUNT(west) <= MAX_UNITS && COUNT(entry) == COUNT(west), "roster size");
static const Deployment saar[] = {
    {"1st Saar", 225, 94, 1, 0, -1},          {"2nd Saar", 222, 93, 0, 0, -1},
    {"3rd Saar", 232, 94, 2, 0, -1},          {"4th Saar", 224, 93, 1, 0, -1},
    {"5th Saar", 229, 94, 2, HW_CAVALRY, -1}, {"6th Saar", 222, 94, 0, 0, -1},
    {"7th Saar", 226, 94, 1, 0, -1},          {"8th Saar", 223, 94, 0, 0, -1},
    {"9th Saar", 231, 95, 2, 0, -1},          {"1st Moselle", 220, 93, 3, 0, 0},
    {"2nd Moselle", 221, 94, 3, 0, 0},        {"3rd Moselle", 221, 95, 3, 0, 0},
    {"1st Lorraine", 224, 95, 4, 0, 1},       {"2nd Lorraine", 226, 96, 4, 0, 1},
    {"1st Vosges", 230, 96, 5, 0, 2},         {"2nd Vosges", 231, 97, 5, 0, 2}};
static const Deployment convoy[] = {{"47th Infantry", 0, 0, 6, 0, -1},
                                    {"39th Infantry", 0, 0, 6, 0, -1},
                                    {"60th Infantry", 0, 0, 6, 0, -1}};
static const Deployment carentan[] = {{"506th PIR", 139, 90, 7, HW_PARACHUTE, -1},
                                      {"501st PIR", 138, 90, 7, HW_PARACHUTE, -1},
                                      {"502nd PIR", 137, 90, 7, HW_PARACHUTE, -1},
                                      {"327th GIR", 140, 90, 7, HW_GLIDER, -1},
                                      {"37th Panzergrenadier", 138, 91, 8, HW_MOTORIZED, 0},
                                      {"38th Panzergrenadier", 139, 91, 8, HW_MOTORIZED, 0},
                                      {"6th Fallschirmjäger", 137, 91, 9, HW_PARACHUTE, 0}};
typedef struct {
    const char *id, *title, *date, *home, *enemy;
    int turns, required, speed, goal_count;
    const char *goals[MAX_GOALS], *ports[MAX_GOALS];
    const Deployment *units;
    int count;
} Scenario;
static const Scenario scenarios[] = {
    {"saar",
     "Defense of the Saar",
     "1939-09-07",
     "Germany",
     "France",
     6,
     2,
     0,
     3,
     {"Saarlouis", "Saarbrücken", "Pirmasens"},
     {0},
     saar,
     COUNT(saar)},
    {"convoy",
     "Channel build-up",
     "1943-11-10",
     "United States",
     "",
     10,
     3,
     68,
     3,
     {"Liverpool", "Bristol", "Plymouth"},
     {"Oran", "Algiers", "Tunis"},
     convoy,
     COUNT(convoy)},
    {"carentan",
     "Hold Carentan",
     "1944-06-13",
     "United States",
     "Germany",
     4,
     1,
     0,
     1,
     {"Carentan"},
     {0},
     carentan,
     COUNT(carentan)},
    {"west",
     "Western Front",
     "1939-09-03",
     "Allies",
     "Axis",
     COUNT(calendar) * 2,
     14,
     0,
     20,
     {"Paris",       "Dunkirk", "Lille",   "Sedan",    "Reims",     "Metz",     "Strasbourg",
      "Cherbourg",   "Caen",    "Lyon",    "Brussels", "Antwerp",   "Bastogne", "Rotterdam",
      "Saarbrücken", "Aachen",  "Cologne", "Essen",    "Frankfurt", "Hanover"},
     {0},
     west,
     COUNT(west)}};
int hw_scenarios(void) { return COUNT(scenarios); }
#define SC(n, field, fallback) (VALID(n, COUNT(scenarios)) ? scenarios[n].field : fallback)
const char *hw_id(int n) { return SC(n, id, ""); }
const char *hw_title(int n) { return SC(n, title, ""); }
const char *hw_date(int n) { return SC(n, date, ""); }
const char *hw_side(int n, int enemy) { return enemy ? SC(n, enemy, "") : SC(n, home, ""); }
int hw_limit(int n) { return SC(n, turns, 0); }
int hw_required(int n) { return SC(n, required, 0); }
int hw_speed(int n) { return SC(n, speed, 0); }

typedef struct {
    int a, b;
} Crossing;
enum { WING = 5, FIELD_UNITS = WING * 2 };
typedef struct {
    Scenario scenario;
    Deployment roster[FIELD_UNITS];
    char replacements[FIELD_UNITS][32];
    int index, first, wins[2], issued[2], lineage[FIELD_UNITS], survived[FIELD_UNITS];
} Series;
typedef struct {
    HWUnit units[MAX_UNITS];
    struct {
        int turn, count, pos[7];
    } trail[MAX_UNITS];
    int lost[MAX_GOALS], turn, result, sailed;
    int fallen, air, plan[2], reserve[2], planned;
    int evacuation;
    int attacks[2], moves[2], captures;
    int nbroken, nlog;
    Crossing broken[MAX_BROKEN];
    char reports[REPORTS][LENGTH];
} State;
typedef struct {
    int length, path[MAX_ROUTE];
} Route;
struct HWGame {
    const Scenario *sc;
    Series series;
    State s, history[MAX_UNITS];
    int undo, goal[MAX_GOALS], port[MAX_GOALS];
    HWOrder options[MAX_ORDERS];
    int noptions;
    Route routes[3][3];
    unsigned char city[N];
    /* The pathfinder reuses these buffers for searches on land and at sea. */
    int parent[N], distance[N], queue[N], heap_index[N], heap_count;
};
static int western(const HWGame *g) { return g->sc->units == west; }
static int series(const HWGame *g) { return g->sc == &g->series.scenario; }
int hw_campaign(int n) { return VALID(n, COUNT(scenarios)) && scenarios[n].units == west; }
const char *hw_sector(const HWGame *g, int i) {
    if (!western(g) || !VALID(i, COUNT(west)))
        return "";
    return hw_place(CELL(west[i].x, west[i].y));
}
int hw_active(const HWGame *g) {
    if (series(g))
        return g->series.first ^ ((g->s.turn - 1) & 1);
    return western(g) && !(g->s.turn & 1);
}
int hw_calendar(const HWGame *g) { return western(g) ? calendar[(g->s.turn - 1) / 2] : 0; }
static int in_low_countries(int p) {
    return owners[p] == BELGIUM || owners[p] == LUXEMBOURG || owners[p] == NETHERLANDS;
}
int hw_neutral(const HWGame *g, int i) {
    const HWUnit *u = hw_unit(g, i);
    return western(g) && u && u->hp && hw_calendar(g) < 19400510 && (u->group == BEL || u->group == NLD);
}
int hw_commandable(const HWGame *g, int i) {
    const HWUnit *u = hw_unit(g, i);
    return u && u->hp && !u->spent && !u->fordLeft && !g->s.result &&
           u->enemy == hw_active(g) && !hw_neutral(g, i);
}
int hw_control(const HWGame *g, int i) {
    if (!VALID(i, g->sc->goal_count))
        return -1;
    if (western(g) && hw_calendar(g) < 19400510 && in_low_countries(g->goal[i]))
        return -1;
    return g->s.lost[i];
}
int hw_strength(const HWGame *g, int side) {
    int n = 0;
    for (int i = 0; i < g->sc->count; i++)
        if (g->s.units[i].enemy == side && !hw_neutral(g, i))
            n += g->s.units[i].hp;
    return n;
}
static void west_event(HWGame *g);
static int west_modifier(const HWGame *g, int side);
static int west_passable(const HWGame *g, int a, int b);
int hw_start(HWGame *g, int n) {
    if (!g || !VALID(n, COUNT(scenarios)))
        return 0;
    const Scenario *sc = &scenarios[n];
    // Keep the route cache only when replaying the same shipping exercise.
    if (sc->speed && g->sc != sc)
        memset(g->routes, 0, sizeof(g->routes));
    g->sc = sc;
    memset(&g->s, 0, sizeof(g->s));
    g->undo = g->noptions = 0;
    g->s.turn = 1;
    for (int i = 0; i < sc->goal_count; i++) {
        g->goal[i] = named(sc->goals[i]);
        g->s.lost[i] = sc->speed > 0 || (western(g) && i >= 14);
        g->port[i] = sc->speed ? named(sc->ports[i]) : -1;
    }
    for (int i = 0; i < sc->count; i++) {
        Deployment d = sc->units[i];
        int p = sc->speed ? g->port[i] : CELL(d.x, d.y);
        g->s.units[i] = (HWUnit){p, 6, 0, d.target >= 0, d.role, d.group, d.target, -1, 0, -1, 0};
    }
    if (western(g)) {
        for (int i = 0; i < sc->count; i++)
            g->s.units[i].hp = 0;
        west_event(g);
    }
    return hw_validate(g);
}
HWGame *hw_create(void) {
#ifdef __wasm__
    static HWGame instance;
    HWGame *g = &instance;
#else
    HWGame *g = calloc(1, sizeof(*g));
    if (!g)
        return NULL;
#endif
    for (int i = 0; i < COUNT(sites); i++)
        g->city[sites[i].pos] = 1;
    hw_start(g, 0);
    return g;
}
void hw_destroy(HWGame *g) {
#ifndef __wasm__
    free(g);
#else
    (void)g;
#endif
}
int hw_scenario(const HWGame *g) { return series(g) ? -1 : (int)(g->sc - scenarios); }
int hw_turn(const HWGame *g) { return g->s.turn; }
int hw_result(const HWGame *g) { return g->s.result; }
int hw_sailed(const HWGame *g) { return g->s.sailed; }
int hw_count(const HWGame *g) { return g->sc->count; }
const HWUnit *hw_unit(const HWGame *g, int i) { return VALID(i, g->sc->count) ? &g->s.units[i] : NULL; }
const char *hw_name(const HWGame *g, int i) {
    return VALID(i, g->sc->count) ? g->sc->units[i].name : "";
}
int hw_at(const HWGame *g, int p) {
    for (int i = 0; i < g->sc->count; i++)
        if (g->s.units[i].pos == p && g->s.units[i].hp)
            return i;
    return -1;
}
int hw_goal_count(const HWGame *g) { return g->sc->goal_count; }
int hw_goal(const HWGame *g, int i) { return VALID(i, g->sc->goal_count) ? g->goal[i] : -1; }
int hw_lost(const HWGame *g, int i) { return VALID(i, g->sc->goal_count) ? g->s.lost[i] : -1; }
int hw_held(const HWGame *g) {
    int h = 0;
    for (int i = 0; i < hw_goal_count(g); i++)
        h += hw_control(g, i) == 0;
    return h;
}
int hw_report_count(const HWGame *g) { return g->s.nlog; }
const char *hw_report(const HWGame *g, int i) { return VALID(i, g->s.nlog) ? g->s.reports[i] : ""; }
static void record(HWGame *g, const char *a, const char *b, const char *c) {
    State *s = &g->s;
    if (s->nlog == REPORTS) {
        for (int i = 1; i < REPORTS; i++)
            memcpy(s->reports[i - 1], s->reports[i], LENGTH);
        s->nlog--;
    }
    char *out = s->reports[s->nlog++];
    const char *parts[] = {a, b, c};
    int n = 0;
    for (int j = 0; j < 3; j++)
        for (const char *p = parts[j]; *p && n < LENGTH - 1; p++)
            out[n++] = *p;
    out[n] = 0;
}
static int broken_index(const HWGame *g, int a, int b) {
    for (int i = 0; i < g->s.nbroken; i++) {
        Crossing e = g->s.broken[i];
        if ((a == e.a && b == e.b) || (a == e.b && b == e.a))
            return i;
    }
    return -1;
}
int hw_broken(const HWGame *g, int a, int b) { return broken_index(g, a, b) >= 0; }
int hw_broken_count(const HWGame *g) { return g->s.nbroken; }
// Fixed-point movement. One internal tick is half a movement point.
static int budget(const HWUnit *u) {
    return (u->role == HW_CAVALRY || u->role == HW_MOTORIZED || u->role == HW_ARMOR) ? 6 : 4;
}
int hw_allowance(const HWGame *g, int i) {
    const HWUnit *u = hw_unit(g, i);
    return u && !g->sc->speed ? budget(u) / 2 : 0;
}
static int allowed(const HWGame *g, int p) {
    if (western(g) || series(g))
        return VALID(p, N) && !wet(p) &&
               (owners[p] == FRANCE || owners[p] == GERMANY || owners[p] == UNITED_KINGDOM ||
                in_low_countries(p) || owners[p] == ITALY);
    return VALID(p, N) && !wet(p) &&
           (owners[p] == FRANCE || (g->sc->units == saar && owners[p] == GERMANY));
}
static int ford_edge(int a, int k) {
    return k >= 0 && (rivers[a] & ~roads[a] & (1 << k));
}
static int cost(const HWGame *g, int a, int k, int b) {
    if (!allowed(g, b) || hw_broken(g, a, b) || (western(g) && !west_passable(g, a, b)))
        return INF;
    if (roads[a] & (1 << k))
        return 1;
    int entry = 1;
    if (!g->city[b])
        switch (terrain[b]) {
        case 'f':
        case 'h':
            entry = 2;
            break;
        case 'm':
        case 'w':
            entry = 3;
            break;
        case 'a':
            return INF;
        }
    return 2 * (entry + (ford_edge(a, k) ? 3 : 0));
}
static int attack_value(const HWGame *g, int i, int target) {
    const HWUnit *u = hw_unit(g, i);
    int bonus = 0;
    for (int k = 0; k < 6; k++) {
        int p = hw_neighbor(target, k), j = hw_at(g, p);
        if (j >= 0 && j != i && g->s.units[j].enemy == u->enemy && !hw_broken(g, p, target))
            bonus = 1;
    }
    char t = terrain[target];
    int cover = g->city[target] || t == 'f' || t == 'h' || t == 'm';
    int stream = (rivers[target] >> direction(target, u->pos)) & 1;
    int hit = 3 + (u->role == HW_ARMOR) + bonus - cover - stream;
    if (western(g))
        hit += west_modifier(g, u->enemy);
    return hit < 1 ? 1 : hit;
}

/* Sea routes include their destination, but exclude the embarkation hex. */
static int goal_index(const HWGame *g, int p) {
    for (int i = 0; i < hw_goal_count(g); i++)
        if (g->goal[i] == p)
            return i;
    return -1;
}
int hw_voyage(HWGame *g, int from, int to) {
    if (!g->sc->speed)
        return -1;
    int i = 0, j = goal_index(g, to);
    while (i < g->sc->count && from != g->port[i])
        i++;
    if (i == g->sc->count || j < 0)
        return -1;
    Route *r = &g->routes[i][j];
    if (r->length)
        return r->length;
    memset(g->parent, 0xff, sizeof(g->parent));
    g->parent[from] = from;
    int count = 1;
    g->queue[0] = from;
    for (int h = 0; h < count && g->parent[to] < 0; h++) {
        int p = g->queue[h];
        for (int k = 0; k < 6; k++) {
            int q = hw_neighbor(p, k);
            if (q < 0 || g->parent[q] >= 0 || (q != to && !sea(q)))
                continue;
            g->queue[count++] = q;
            g->parent[q] = p;
        }
    }
    if (g->parent[to] < 0)
        return -1;
    int n = 0;
    for (int p = to; p != from; p = g->parent[p]) {
        if (n == MAX_ROUTE)
            return -1;
        g->queue[n++] = p;
    }
    for (int a = 0; a < n; a++)
        r->path[a] = g->queue[n - 1 - a];
    return r->length = n;
}
int hw_leg(const HWGame *g, int i, int index) {
    const HWUnit *u = hw_unit(g, i);
    if (!g->sc->speed || !u || !VALID(index, u->remaining))
        return -1;
    int j = goal_index(g, u->destination);
    if (j < 0)
        return -1;
    const Route *r = &g->routes[i][j];
    return r->path[r->length - u->remaining + index];
}
static HWOrder option(int kind, int p, int value) {
    return (HWOrder){kind, p, value, {-1, -1, -1, -1, -1}, 0};
}
static void add(HWGame *g, int kind, int p, int value) {
    if (g->noptions < MAX_ORDERS)
        g->options[g->noptions++] = option(kind, p, value);
}
/* Bounded Dijkstra in half-point buckets. A radius of six contains 126
   possible destinations (including attacks), plus at most six bridge actions.
   Only settle a hex once its minimum cost is known. Prefer fewer steps on ties. */
static void expand_orders(HWGame *g, int i, const HWOrder *from) {
    const HWUnit *u = hw_unit(g, i);
    const int p = from->hex;
    for (int k = 0; k < 6; k++) {
        int q = hw_neighbor(p, k), step = cost(g, p, k, q);
        if (step == INF || q == u->pos)
            continue;
        int d = from->value + step;
        if (from->value && d > budget(u))
            continue;
        int j = hw_at(g, q);
        if (j >= 0) {
            if (!from->value && u->enemy != g->s.units[j].enemy)
                add(g, HW_ATTACK, q, attack_value(g, i, q));
            continue;
        }
        // Only a direct ford may exceed this turn's allowance. A cheaper
        // path via a nearby bridge can still replace it in the search.
        if (d > budget(u) && !ford_edge(p, k))
            continue;
        int n = 0;
        while (n < g->noptions && g->options[n].hex != q)
            n++;
        HWOrder next = *from;
        if (from->value) {
            int a = 0;
            while (a < 5 && next.via[a] >= 0)
                a++;
            if (a >= 5)
                continue;
            next.via[a] = p;
        }
        next.hex = q;
        next.value = d;
        next.roadSteps += step == 1;
        if (n < g->noptions) {
            const HWOrder *old = &g->options[n];
            if (old->value < d)
                continue;
            if (old->value == d) {
                int t = 0;
                while (t < 5 && old->via[t] >= 0 && next.via[t] >= 0)
                    t++;
                if (t == 5 || old->via[t] < 0)
                    continue;
            }
        } else if (g->noptions == MAX_ORDERS)
            continue;
        else
            g->noptions++;
        g->options[n] = next;
    }
}
int hw_orders(HWGame *g, int i) {
    g->noptions = 0;
    const HWUnit *u = hw_unit(g, i);
    if (!hw_commandable(g, i))
        return 0;
    int speed = g->sc->speed;
    if (speed) {
        if (g->s.sailed || u->destination >= 0)
            return 0;
        for (int j = 0; j < hw_goal_count(g); j++) {
            int to = g->goal[j], assigned = 0;
            for (int z = 0; z < g->sc->count; z++)
                assigned |= g->s.units[z].destination == to;
            if (assigned)
                continue;
            int n = hw_voyage(g, u->pos, to);
            if (n > 0)
                add(g, HW_SAIL, to, (n + speed - 1) / speed);
        }
    } else {
        HWOrder root = option(HW_MOVE, u->pos, 0);
        expand_orders(g, i, &root);
        for (int spent = 1; spent < budget(u); spent++) {
            for (int n = 0; n < g->noptions; n++) {
                if (g->options[n].kind == HW_MOVE && g->options[n].value == spent)
                    expand_orders(g, i, &g->options[n]);
            }
        }
        for (int k = 0; k < 6; k++)
            if ((roads[u->pos] & rivers[u->pos]) & (1 << k)) {
                int j = hw_neighbor(u->pos, k), repair = hw_broken(g, u->pos, j);
                if ((!western(g) || west_passable(g, u->pos, j)) &&
                    (repair || g->s.nbroken < MAX_BROKEN))
                    add(g, HW_BRIDGE, j, repair);
            }
    }
    return g->noptions;
}
const HWOrder *hw_option(const HWGame *g, int i) {
    return VALID(i, g->noptions) ? &g->options[i] : NULL;
}
static void occupy(HWGame *g, int i, int p) {
    HWUnit *u = &g->s.units[i];
    u->pos = p;
    int j = goal_index(g, p);
    if (j >= 0 && g->s.lost[j] != u->enemy) {
        if (series(g))
            g->s.captures++;
        g->s.lost[j] = u->enemy;
        const char *place = hw_place(p);
        record(g, *place ? place : "Objective", u->enemy ? " fell" : " secured", "");
    }
}
static void begin_trail(HWGame *g, int i) {
    g->s.trail[i].turn = g->s.turn;
    g->s.trail[i].count = 1;
    g->s.trail[i].pos[0] = g->s.units[i].pos;
}
static void append_trail(HWGame *g, int i, int p) {
    if (p >= 0 && g->s.trail[i].count < 7)
        g->s.trail[i].pos[g->s.trail[i].count++] = p;
}
int hw_trail(const HWGame *g, int i, int index) {
    if (!VALID(i, g->sc->count) || g->s.trail[i].turn < g->s.turn - (western(g) ? 2 : 1) ||
        !VALID(index, g->s.trail[i].count))
        return -1;
    return g->s.trail[i].pos[index];
}
// Pay on departure and at the start of each subsequent friendly turn.
// The far bank is never reserved. Combat or another move can block it.
static int continue_ford(HWGame *g, int i) {
    HWUnit *u = &g->s.units[i];
    if (!u->fordLeft)
        return 0;
    int p = u->ford, k = direction(u->pos, p);
    if (!u->hp || !ford_edge(u->pos, k) || cost(g, u->pos, k, p) == INF || hw_at(g, p) >= 0) {
        u->ford = -1;
        u->fordLeft = 0;
        if (u->hp)
            record(g, hw_name(g, i), " crossing blocked. Order cancelled.", "");
        return 0;
    }
    u->spent = 1;
    u->fordLeft -= budget(u) / 2;
    if (u->fordLeft <= 0) {
        u->fordLeft = 0;
        u->ford = -1;
        begin_trail(g, i);
        append_trail(g, i, p);
        occupy(g, i, p);
        record(g, hw_name(g, i), " crossed the river", "");
    }
    return 1;
}
static void start_ford(HWGame *g, int i, int p, int ticks) {
    HWUnit *u = &g->s.units[i];
    u->ford = p;
    u->fordLeft = ticks / 2;
    g->s.trail[i].count = 0;
    record(g, hw_name(g, i), " started a river crossing", "");
    continue_ford(g, i);
}
static void resume_fords(HWGame *g) {
    for (int i = 0; i < g->sc->count; i++)
        if (g->s.units[i].enemy == hw_active(g))
            continue_ford(g, i);
}
static void attack(HWGame *g, int i, int j) {
    begin_trail(g, i);
    append_trail(g, i, g->s.units[j].pos);
    HWUnit *u = &g->s.units[i], *v = &g->s.units[j];
    int hit = attack_value(g, i, v->pos);
    if (hit >= v->hp) {
        v->hp = 0;
        record(g, hw_name(g, i), " eliminated ", hw_name(g, j));
        int k = direction(u->pos, v->pos);
        if (ford_edge(u->pos, k))
            start_ford(g, i, v->pos, cost(g, u->pos, k, v->pos));
        else
            occupy(g, i, v->pos);
    } else {
        v->hp -= hit;
        u->hp--;
        char msg[] = " hit for 0 · ";
        msg[9] = (char)('0' + hit);
        record(g, hw_name(g, i), msg, hw_name(g, j));
    }
}
static void perform(HWGame *g, int i, HWOrder order) {
    HWUnit *u = &g->s.units[i];
    int p = order.hex;
    if (series(g)) {
        g->s.moves[u->enemy] += order.kind == HW_MOVE;
        g->s.attacks[u->enemy] += order.kind == HW_ATTACK;
    }
    switch (order.kind) {
    case HW_MOVE:
        if (order.value > budget(u)) {
            start_ford(g, i, p, order.value);
            break;
        }
        begin_trail(g, i);
        for (int j = 0; j < 5 && order.via[j] >= 0; j++) {
            append_trail(g, i, order.via[j]);
            occupy(g, i, order.via[j]);
        }
        append_trail(g, i, p);
        occupy(g, i, p);
        record(g, hw_name(g, i), g->city[p] ? " moved to " : " advanced", hw_place(p));
        break;
    case HW_ATTACK:
        attack(g, i, hw_at(g, p));
        break;
    case HW_BRIDGE: {
        g->s.trail[i].count = 0;
        int at = broken_index(g, u->pos, p);
        if (at >= 0)
            g->s.broken[at] = g->s.broken[--g->s.nbroken];
        else
            g->s.broken[g->s.nbroken++] = (Crossing){u->pos, p};
        record(g, hw_name(g, i), at >= 0 ? " repaired a bridge" : " demolished a bridge", "");
        break;
    }
    case HW_SAIL:
        u->destination = p;
        u->remaining = hw_voyage(g, u->pos, p);
        g->s.sailed = 1;
        record(g, hw_name(g, i), " embarked for ", hw_place(p));
        break;
    }
    u->spent = 1;
}

static void sail(HWGame *g) {
    for (int i = 0; i < g->sc->count; i++) {
        HWUnit *u = &g->s.units[i];
        if (!u->remaining)
            continue;
        for (int k = 0; k < g->sc->speed && u->remaining; k++) {
            int next = hw_leg(g, i, 0);
            if (hw_at(g, next) >= 0)
                break;
            u->pos = next;
            u->remaining--;
        }
        if (!u->remaining) {
            g->s.lost[goal_index(g, u->pos)] = 0;
            record(g, hw_name(g, i), " reached ", hw_place(u->pos));
        }
    }
    if (hw_held(g) == g->sc->required)
        g->s.result = 1;
    else if (g->s.turn >= g->sc->turns)
        g->s.result = -1;
    else {
        g->s.turn++;
        g->s.sailed = 0;
    }
}

/* Indexed min-heap. Each frontier hex takes one slot even if its best
   distance changes. Ties are broken by hex number on both targets. */
static int precedes(HWGame *g, int a, int b) {
    return g->distance[a] == g->distance[b] ? a < b : g->distance[a] < g->distance[b];
}
static void set_item(HWGame *g, int slot, int p) {
    g->queue[slot] = p;
    g->heap_index[p] = slot;
}
static void push(HWGame *g, int p) {
    int slot = g->heap_index[p];
    if (slot < 0)
        slot = g->heap_count++;
    while (slot > 0) {
        int up = (slot - 1) / 2;
        if (!precedes(g, p, g->queue[up]))
            break;
        set_item(g, slot, g->queue[up]);
        slot = up;
    }
    set_item(g, slot, p);
}
static int pop(HWGame *g) {
    int root = g->queue[0], last = g->queue[--g->heap_count], slot = 0;
    while (slot * 2 + 1 < g->heap_count) {
        int child = slot * 2 + 1;
        if (child + 1 < g->heap_count && precedes(g, g->queue[child + 1], g->queue[child]))
            child++;
        if (!precedes(g, g->queue[child], last))
            break;
        set_item(g, slot, g->queue[child]);
        slot = child;
    }
    if (g->heap_count)
        set_item(g, slot, last);
    g->heap_index[root] = -1;
    return root;
}
static int route(HWGame *g, HWUnit *u, int goal) {
    memset(g->distance, 0x3f, sizeof(g->distance));
    memset(g->heap_index, 0xff, sizeof(g->heap_index));
    g->heap_count = 0;
    g->distance[u->pos] = 0;
    push(g, u->pos);
    while (g->heap_count) {
        int a = pop(g);
        if (a == goal) {
            int n = 0;
            for (int p = a; p != u->pos; p = g->parent[p])
                g->queue[n++] = p;
            return n;
        }
        if (g->distance[a] > 160)
            break;
        for (int k = 0; k < 6; k++) {
            int b = hw_neighbor(a, k), step = cost(g, a, k, b);
            if (step == INF || (step > budget(u) && !ford_edge(a, k)))
                continue;
            int j = hw_at(g, b);
            if (j >= 0 && g->s.units[j].enemy)
                continue;
            int next = g->distance[a] + step + (j >= 0 ? 6 : 0);
            if (next >= g->distance[b])
                continue;
            g->parent[b] = a;
            g->distance[b] = next;
            push(g, b);
        }
    }
    return 0;
}
static int adjacent(const HWGame *g, int p) {
    int target = -1;
    for (int k = 0; k < 6; k++) {
        int b = hw_neighbor(p, k), j = hw_at(g, b);
        if (j < 0 || g->s.units[j].enemy || hw_broken(g, p, b))
            continue;
        if (target < 0 || g->s.units[j].hp < g->s.units[target].hp)
            target = j;
    }
    return target;
}
static void advance(HWGame *g, int i) {
    HWUnit *u = &g->s.units[i];
    if (continue_ford(g, i))
        return;
    if (goal_index(g, u->pos) >= 0)
        return;
    int j = adjacent(g, u->pos);
    if (j >= 0) {
        attack(g, i, j);
        return;
    }
    for (int a = -1; a < hw_goal_count(g); a++) {
        if (a == u->target)
            continue;
        int t = a < 0 ? u->target : a;
        if (g->s.lost[t])
            continue;
        int n = route(g, u, g->goal[t]);
        if (!n)
            continue;
        int left = budget(u);
        begin_trail(g, i);
        while (n) {
            int p = g->queue[--n];
            int k = direction(u->pos, p), step = cost(g, u->pos, k, p);
            if (left == budget(u) && ford_edge(u->pos, k) && hw_at(g, p) < 0) {
                start_ford(g, i, p, step);
                return;
            }
            left -= step;
            if (left < 0 || hw_at(g, p) >= 0)
                break;
            append_trail(g, i, p);
            occupy(g, i, p);
            if (adjacent(g, p) >= 0)
                break;
        }
        return;
    }
}
static void end_turn(HWGame *g) {
    g->undo = g->noptions = 0;
    if (g->sc->speed) {
        sail(g);
        return;
    }
    int n = g->sc->count;
    for (int i = 0; i < n; i++) {
        HWUnit *u = &g->s.units[i];
        if (!u->enemy && u->hp && !u->spent && u->hp < 6)
            u->hp++;
    }
    for (int i = 0; i < n; i++)
        if (g->s.units[i].enemy && g->s.units[i].hp)
            advance(g, i);
    int live[2] = {0, 0};
    for (int i = 0; i < n; i++)
        live[g->s.units[i].enemy] += g->s.units[i].hp > 0;
    if (!hw_held(g) || !live[0])
        g->s.result = -1;
    else if (!live[1])
        g->s.result = 1;
    else if (g->s.turn == g->sc->turns)
        g->s.result = hw_held(g) >= g->sc->required ? 1 : -1;
    else {
        g->s.turn++;
        for (int i = 0; i < n; i++)
            g->s.units[i].spent = 0;
        resume_fords(g);
    }
}
static int proximity(HWGame *g, int origin, int p) {
    int best = INF;
    for (int k = 0; k < hw_goal_count(g); k++) {
        int q = g->goal[k];
        if (q != origin && hw_at(g, q) >= 0)
            continue;
        int dx = 2 * (q % W - p % W) + ((q / W) & 1) - ((p / W) & 1), dy = q / W - p / W;
        int d = 3 * dx * dx + 9 * dy * dy;
        if (d < best)
            best = d;
    }
    return best;
}
static void automate(HWGame *g, int policy, int group) {
    if (policy == HW_PASSIVE)
        return;
    if (g->sc->speed) {
        /* Compare all available departures, longest or shortest first. */
        int who = -1, score = -INF;
        HWOrder best = {0};
        for (int i = 0; i < g->sc->count; i++) {
            int count = hw_orders(g, i);
            for (int k = 0; k < count; k++) {
                HWOrder opt = g->options[k];
                int d = hw_voyage(g, g->s.units[i].pos, opt.hex);
                int s = policy == HW_HOLD ? -d : d;
                if (s > score) {
                    score = s;
                    who = i;
                    best = opt;
                }
            }
        }
        if (who >= 0)
            perform(g, who, best);
        return;
    }
    for (int i = 0; i < g->sc->count; i++) {
        if (group >= 0 && g->s.units[i].group != group)
            continue;
        int n = hw_orders(g, i);
        if (!n)
            continue;
        HWUnit *u = &g->s.units[i];
        int best = -1, hp = 7, dist = proximity(g, u->pos, u->pos);
        for (int j = 0; j < n; j++) {
            HWOrder o = g->options[j];
            if (o.kind == HW_ATTACK) {
                int remaining = g->s.units[hw_at(g, o.hex)].hp;
                if (remaining < hp && (u->hp > 1 || remaining <= o.value)) {
                    best = j;
                    hp = remaining;
                }
            } else if (o.kind == HW_MOVE && hp == 7 && policy == HW_BALANCED) {
                // A shifting target should not send a defender straight back
                // across the same river unless the far bank is an objective.
                if (o.value > budget(u) && hw_trail(g, i, 0) == o.hex && goal_index(g, o.hex) < 0)
                    continue;
                int d = proximity(g, u->pos, o.hex);
                if (d < dist) {
                    best = j;
                    dist = d;
                }
            }
        }
        if (best >= 0)
            perform(g, i, g->options[best]);
    }
}
#include "Western.inc"
#include "Battles.inc"
int hw_apply(HWGame *g, int kind, int i, int hex) {
    if (kind == HW_NEXT_BATTLE)
        return !i && !hex && hw_battle_next(g);
    if (!g || g->s.result)
        return 0;
    if (kind == HW_PLAN && western(g)) {
        int side = hw_active(g);
        if (!VALID(i, 2) || g->s.plan[side] == i || g->s.planned || g->undo == MAX_UNITS)
            return 0;
        g->history[g->undo++] = g->s;
        g->s.plan[side] = i;
        g->s.planned = 1;
        return 1;
    }
    if (kind == HW_GROUP) {
        if (!VALID(i, COUNT(groups)) || g->sc->speed || g->undo == MAX_UNITS)
            return 0;
        State *prior = &g->history[g->undo];
        *prior = g->s;
        if (series(g))
            battle_ai(g, HW_BALANCED, i);
        else if (western(g))
            west_ai(g, HW_BALANCED, i);
        else
            automate(g, HW_BALANCED, i);
        g->noptions = 0;
        for (int j = 0; j < g->sc->count; j++)
            if (prior->units[j].spent != g->s.units[j].spent) {
                g->undo++;
                return 1;
            }
        return 0;
    }
    if (kind == HW_AUTO || kind == HW_END) {
        if (kind == HW_AUTO) {
            if (!VALID(i, 3))
                return 0;
            if (series(g))
                battle_ai(g, i, -1);
            else if (western(g))
                west_ai(g, i, -1);
            else
                automate(g, i, -1);
        }
        if (series(g))
            battle_end(g);
        else if (western(g))
            west_end(g);
        else
            end_turn(g);
        return 1;
    }
    int n = hw_orders(g, i);
    for (int j = 0; j < n; j++) {
        HWOrder order = g->options[j];
        if (order.kind != kind || order.hex != hex)
            continue;
        if (g->undo == MAX_UNITS)
            return 0;
        g->history[g->undo++] = g->s;
        perform(g, i, order);
        g->noptions = 0;
        return 1;
    }
    return 0;
}
int hw_can_undo(const HWGame *g) { return g->undo > 0; }
int hw_undo(HWGame *g) {
    if (!g->undo)
        return 0;
    g->s = g->history[--g->undo];
    g->noptions = 0;
    return 1;
}
int hw_validate(const HWGame *g) {
    if (!g || !g->sc || g->s.turn < 1 || g->s.turn > g->sc->turns)
        return 0;
    for (int i = 0; i < g->sc->count; i++) {
        const HWUnit *u = hw_unit(g, i);
        if (!VALID(u->pos, N) || !VALID(u->hp, hw_max_strength(g, i) + 1) || !VALID(u->group, COUNT(groups)))
            return 0;
        if (!u->hp)
            continue;
        if (hw_at(g, u->pos) != i)
            return 0;
        if (!g->sc->speed && !allowed(g, u->pos))
            return 0;
        if (u->fordLeft && (g->sc->speed || !VALID(u->fordLeft, 5) ||
                            !ford_edge(u->pos, direction(u->pos, u->ford))))
            return 0;
        if (g->sc->speed) {
            if (u->remaining) {
                if (u->pos != g->port[i] && !sea(u->pos))
                    return 0;
                if (direction(u->pos, hw_leg(g, i, 0)) < 0)
                    return 0;
            } else if (u->pos != (u->destination < 0 ? g->port[i] : u->destination))
                return 0;
        }
    }
    for (int i = 0; i < hw_goal_count(g); i++) {
        int p = g->goal[i], u = hw_at(g, p);
        if (!VALID(p, N) || wet(p) || (u >= 0 && g->s.units[u].enemy != g->s.lost[i]))
            return 0;
    }
    for (int i = 0; i < g->s.nbroken; i++) {
        Crossing e = g->s.broken[i];
        int k = direction(e.a, e.b);
        if (k < 0 || !(roads[e.a] & rivers[e.a] & (1 << k)))
            return 0;
    }
    return 1;
}
/* Deterministic replay fingerprint, independent of addresses and padding. */
unsigned int hw_digest(const HWGame *g) {
    unsigned int x = (unsigned)hw_scenario(g);
#define FEED(v) x = x * 16777619u + (unsigned)(v)
    if (series(g)) {
        FEED(g->series.index);
        FEED(g->series.first);
        FEED(g->s.captures);
        for (int i = 0; i < 2; i++) {
            FEED(g->series.wins[i]);
            FEED(g->series.issued[i]);
            FEED(g->s.attacks[i]);
            FEED(g->s.moves[i]);
        }
        for (int i = 0; i < FIELD_UNITS; i++) {
            FEED(g->series.survived[i]);
            FEED(g->series.lineage[i]);
            FEED(g->s.units[i].role);
            FEED(g->s.units[i].group);
        }
    }
    FEED(g->s.turn);
    FEED(g->s.result);
    FEED(g->s.sailed);
    for (int i = 0; i < g->sc->count; i++) {
        const HWUnit *u = hw_unit(g, i);
        FEED(u->pos);
        FEED(u->hp);
        FEED(u->spent);
        FEED(u->destination);
        FEED(u->remaining);
        if (u->fordLeft) {
            FEED(u->ford);
            FEED(u->fordLeft);
        }
    }
    for (int i = 0; i < hw_goal_count(g); i++) {
        FEED(g->goal[i]);
        FEED(g->s.lost[i]);
    }
    for (int i = 0; i < g->s.nbroken; i++) {
        FEED(g->s.broken[i].a);
        FEED(g->s.broken[i].b);
    }
    if (western(g)) {
        FEED(g->s.fallen);
        FEED(g->s.air);
        FEED(g->s.planned);
        FEED(g->s.evacuation);
        for (int i = 0; i < 2; i++) {
            FEED(g->s.plan[i]);
            FEED(g->s.reserve[i]);
        }
        for (int i = 0; i < g->sc->count; i++)
            FEED(g->s.units[i].group);
    }
#undef FEED
    return x;
}
