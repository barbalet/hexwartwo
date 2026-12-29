// A Series owns its deployment and continuation state. Combat, movement,
// undo, roads, bridges and deferred fords are the ordinary HexCore rules.
typedef struct {
    const char *place;
    int bearing;
} Sector;
typedef struct {
    const char *name, *period;
    int pool[4], attacker;
    Sector sectors[5];
} Operation;
#include "Operations.inc"

static const struct {
    const char *title, *order;
    int goals, required, rounds;
} missions[] = {{"Vanguard", "Take the forward post by the deadline.", 1, 1, 5},
                {"Broad front", "Control two of the three objectives.", 3, 2, 7},
                {"Counterattack", "Retake the town before time runs out.", 1, 1, 6},
                {"Breakthrough", "Control the town and the exit hex.", 2, 2, 8}};
enum { OP_SIZE = COUNT(missions) * COUNT(operations[0].sectors) };
int hw_battles(void) { return COUNT(operations) * OP_SIZE; }
int hw_operation_size(void) { return OP_SIZE; }
static const Sector *sector(int n) { return &operations[n / OP_SIZE].sectors[n % OP_SIZE / COUNT(missions)]; }
int hw_battle(const HWGame *g) { return g && series(g) ? g->series.index : -1; }
const char *hw_operation(int n) { return VALID(n, hw_battles()) ? operations[n / OP_SIZE].name : ""; }
const char *hw_period(int n) { return VALID(n, hw_battles()) ? operations[n / OP_SIZE].period : ""; }
const char *hw_location(int n) { return VALID(n, hw_battles()) ? sector(n)->place : ""; }
const char *hw_mission(int n) { return VALID(n, hw_battles()) ? missions[n % COUNT(missions)].title : ""; }
const char *hw_objective(int n) { return VALID(n, hw_battles()) ? missions[n % COUNT(missions)].order : ""; }
int hw_battle_limit(int n) { return VALID(n, hw_battles()) ? 2 * missions[n % COUNT(missions)].rounds : 0; }
int hw_battle_wins(const HWGame *g, int side) {
    return hw_battle(g) >= 0 && VALID(side, 2) ? g->series.wins[side] : 0;
}
int hw_battle_attacks(const HWGame *g, int side) {
    return hw_battle(g) >= 0 && VALID(side, 2) ? g->s.attacks[side] : 0;
}
int hw_battle_moves(const HWGame *g, int side) {
    return hw_battle(g) >= 0 && VALID(side, 2) ? g->s.moves[side] : 0;
}
int hw_battle_captures(const HWGame *g) { return hw_battle(g) >= 0 ? g->s.captures : 0; }
int hw_survived(const HWGame *g, int i) {
    return hw_battle(g) >= 0 && VALID(i, FIELD_UNITS) ? g->series.survived[i] : 0;
}
int hw_lineage(const HWGame *g, int i) {
    return hw_battle(g) >= 0 && VALID(i, FIELD_UNITS) ? g->series.lineage[i] : -1;
}
int hw_max_strength(const HWGame *g, int i) {
    int xp = hw_survived(g, i);
    return 6 + (xp >= 2) + (xp >= 4);
}

static int shift_hex(int p, int bearing, int n) {
    while (n-- > 0)
        p = hw_neighbor(p, bearing % 6);
    return p;
}
// Only deploy in the connected component of the chosen town. Rank local
// alternatives when a requested flank falls at sea or across a neutral border.
static int field_cells(HWGame *g, int town) {
    if (!allowed(g, town))
        return 0;
    int count = 1;
    g->queue[0] = town;
    for (int q = 0; q < count; q++) {
        int p = g->queue[q];
        for (int k = 0; k < 6; k++) {
            int b = hw_neighbor(p, k);
            if (!allowed(g, b) || separation(town, b) > 6 || (cost(g, p, k, b) > 4 && !ford_edge(p, k)))
                continue;
            int j = 0;
            while (j < count && g->queue[j] != b)
                j++;
            if (j == count)
                g->queue[count++] = b;
        }
    }
    return count;
}
static int field_position(HWGame *g, int count, int ideal, int unit, int usedGoals) {
    int best = -1, high = -INF;
    for (int k = 0; k < count; k++) {
        int p = g->queue[k], score = -11 * separation(ideal, p) + (roads[p] ? 4 : 0);
        int ok = 1;
        for (int j = 0; j < usedGoals; j++) {
            int d = separation(p, g->goal[j]);
            if (!d && (unit < 0 || unit / WING == g->series.first))
                ok = 0;
            if (unit < 0 && d < 2)
                score -= 20;
        }
        for (int j = 0; j < unit; j++) {
            int d = separation(p, g->s.units[j].pos);
            if (!d)
                ok = 0;
            if (j / WING != unit / WING && d == 1)
                score -= 18;
        }
        if (ok && score > high) {
            high = score;
            best = p;
        }
    }
    return best;
}

// Each side receives named formations from its campaign pools first. A
// destroyed regiment is permanently retired. Subsequent drafts are numbered
// reserve regiments, never a revival of a destroyed veteran.
static void commission(Series *b, int slot) {
    int side = slot / WING, serial = ++b->issued[side];
    b->lineage[slot] = 2 * serial + side;
    b->survived[slot] = 0;
    const int *pool = operations[b->index / OP_SIZE].pool + 2 * side;
    int left = serial;
    for (int rank = 0; rank < COUNT(west); rank++) {
        int found = 0;
        for (int j = 0; j < 2; j++) {
            if (j && pool[0] == pool[1])
                continue;
            int num = 0;
            for (int k = 0; k < COUNT(west); k++) {
                if (west[k].group != pool[j] || num++ != rank)
                    continue;
                if (--left == 0) {
                    b->roster[slot] = west[k];
                    return;
                }
                found = 1;
                break;
            }
        }
        if (!found)
            break;
    }
    char *p = b->replacements[slot];
    const char *prefix = side ? "Axis reserve " : "Allied reserve ";
    while (*prefix)
        *p++ = *prefix++;
    if (left >= 10)
        *p++ = '0' + left / 10;
    *p++ = '0' + left % 10;
    *p = 0;
    b->roster[slot] = (Deployment){
        b->replacements[slot], 0, 0, pool[slot % 2], slot % WING == 1 ? HW_MOTORIZED : HW_INFANTRY, side - 1};
}
static int setup_battle(HWGame *g, int n, int carry) {
    if (!g || !VALID(n, hw_battles()))
        return 0;
    Series *b = &g->series;
    int hp[FIELD_UNITS];
    for (int i = 0; i < FIELD_UNITS; i++)
        hp[i] = carry ? g->s.units[i].hp : 0;
    if (!carry)
        memset(b, 0, sizeof(*b));
    memset(&g->s, 0, sizeof(g->s));
    g->undo = g->noptions = 0;
    g->s.turn = 1;
    b->index = n;
    int m = n % COUNT(missions), town = named(hw_location(n));
    b->first = operations[n / OP_SIZE].attacker ^ (m == 2);
    b->scenario = (Scenario){.id = "series",
                             .title = hw_mission(n),
                             .home = "Allies",
                             .enemy = "Axis",
                             .turns = hw_battle_limit(n),
                             .required = missions[m].required,
                             .goal_count = missions[m].goals,
                             .units = b->roster,
                             .count = FIELD_UNITS};
    g->sc = &b->scenario;
    int cells = field_cells(g, town);
    if (cells < FIELD_UNITS + g->sc->goal_count)
        return 0;
    int dir = (sector(n)->bearing + (m == 2 ? 3 : 0)) % 6;
    for (int j = 0; j < g->sc->goal_count; j++) {
        int ideal = m == 0 ? shift_hex(town, dir, 2) : town;
        if (j)
            ideal = shift_hex(town, dir + (m == 3 ? 3 : j == 1 ? 2 : 4), m == 3 ? 3 : 2);
        g->goal[j] = field_position(g, cells, ideal, -1, j);
        if (g->goal[j] < 0)
            return 0;
        g->s.lost[j] = 1 - b->first;
    }
    for (int i = 0; i < FIELD_UNITS; i++) {
        int side = i / WING, slot = i % WING, assault = side == b->first;
        if (hp[i])
            b->survived[i]++;
        else
            commission(b, i);
        int cap = hw_max_strength(g, i);
        // Field replacements restore at most two points between actions.
        int strength = hp[i] ? (hp[i] + 2 < cap ? hp[i] + 2 : cap) : 6;
        int rank = (slot + n % OP_SIZE) % WING;
        int depth = assault ? (m == 1 ? 3 : 2) + (rank >= 3) : 1 + (rank >= 3);
        int ideal = shift_hex(g->goal[0], dir + (assault ? 0 : 3), depth);
        if (rank)
            ideal = shift_hex(ideal, dir + (rank % 2 ? 2 : 4), m == 1 || rank >= 3 ? 2 : 1);
        if (!assault && !rank && m != 0)
            ideal = town;
        if (!assault && m == 1 && (rank == 1 || rank == 2))
            ideal = g->goal[rank];
        int p = field_position(g, cells, ideal, i, g->sc->goal_count);
        if (p < 0)
            return 0;
        Deployment d = b->roster[i];
        g->s.units[i] = (HWUnit){p, strength, 0, side, d.role, d.group, -1, -1, 0, -1, 0};
    }
    record(g, b->first ? "Axis attack " : "Allies attack ", hw_location(n), "");
    return hw_validate(g);
}
int hw_battle_start(HWGame *g, int n) { return setup_battle(g, n, 0); }
int hw_battle_next(HWGame *g) {
    int n = hw_battle(g);
    return n >= 0 && g->s.result && setup_battle(g, n + 1, (n + 1) % OP_SIZE != 0);
}
int hw_battle_seek(HWGame *g, int n) {
    if (!VALID(n, hw_battles()) || !hw_battle_start(g, n - n % OP_SIZE))
        return 0;
    while (g->series.index < n) {
        while (!g->s.result)
            if (!hw_apply(g, HW_AUTO, HW_BALANCED, 0))
                return 0;
        if (!hw_battle_next(g))
            return 0;
    }
    return 1;
}

// Distance to each objective through passable hexes. In estuaries
// the closest hex as the crow flies can be on the wrong side of open water.
enum { REACH = 14 };
static void battle_field(HWGame *g, int *distance, int goal) {
    // Initialize only the local rectangle (one extra cell for the boundary).
    for (int r = goal / W - REACH - 1; r <= goal / W + REACH + 1; r++) {
        for (int q = goal % W - REACH - 1; q <= goal % W + REACH + 1; q++)
            if (VALID(r, H) && VALID(q, W))
                distance[CELL(q, r)] = INF;
    }
    int count = 1;
    g->queue[0] = goal;
    distance[goal] = 0;
    for (int i = 0; i < count; i++) {
        int p = g->queue[i];
        if (distance[p] == REACH)
            break;
        for (int k = 0; k < 6; k++) {
            int q = hw_neighbor(p, k);
            if (q < 0 || distance[q] != INF || cost(g, p, k, q) == INF)
                continue;
            distance[q] = distance[p] + 1;
            g->queue[count++] = q;
        }
    }
}
// Compare legal destinations with standing fast. Weight a vacant objective
// above supporting a garrison, but prefer cutting off a damaged defender.
static int tactical_value(HWGame *g, int i, int p, int *const *field) {
    HWUnit *u = &g->s.units[i];
    int best = -INF, foes = 0, support = 0;
    int lead = (g->series.first ? hw_goal_count(g) - hw_held(g) : hw_held(g)) >= g->sc->required;
    int push = lead != (g->series.first == u->enemy);
    for (int j = 0; j < hw_goal_count(g); j++) {
        int target = g->goal[j], d = separation(p, target);
        if (d <= REACH && field[j][p] != INF)
            d = field[j][p];
        int v = (g->s.lost[j] != u->enemy ? (push ? 55 : 21) : 0) - d * 16;
        if (p == target)
            v += 32;
        else if (hw_at(g, target) >= 0 && g->s.lost[j] == u->enemy)
            v -= 12;
        if (v > best)
            best = v;
    }
    for (int j = 0; j < FIELD_UNITS; j++) {
        HWUnit *v = &g->s.units[j];
        if (v->hp && i != j && separation(p, v->pos) == 1) {
            if (u->enemy == v->enemy)
                support++;
            else
                foes++;
        }
    }
    return best + (terrain[p] == 'f' || terrain[p] == 'h' ? 4 : 0) + (foes ? (u->hp >= 4 ? 10 : -6) : 0) -
           4 * foes + 2 * support;
}
static void battle_ai(HWGame *g, int policy, int group) {
    if (policy == HW_PASSIVE)
        return;
    // The ordinary land order generator leaves the route scratch arrays free.
    int *field[] = {g->distance, g->parent, g->heap_index};
    for (int i = 0; i < hw_goal_count(g); i++)
        battle_field(g, field[i], g->goal[i]);
    int side = hw_active(g);
    for (int j = 0; j < WING; j++) {
        int i = side * WING + j;
        HWUnit *u = &g->s.units[i];
        if (!hw_commandable(g, i) || (group >= 0 && u->group != group))
            continue;
        int count = hw_orders(g, i), best = -1, high = tactical_value(g, i, u->pos, field);
        for (int k = 0; k < count; k++) {
            HWOrder o = g->options[k];
            int score;
            if (o.kind == HW_ATTACK) {
                int hp = g->s.units[hw_at(g, o.hex)].hp;
                score = 100 + 4 * o.value - hp + 9 * (goal_index(g, o.hex) >= 0) + 25 * (o.value >= hp);
                if (u->hp == 1 && o.value < hp)
                    continue;
            } else if (o.kind == HW_MOVE && policy == HW_BALANCED) {
                score = tactical_value(g, i, o.hex, field) - o.value;
            } else
                continue;
            if (score > high) {
                high = score;
                best = k;
            }
        }
        if (best >= 0)
            perform(g, i, g->options[best]);
    }
}
static void battle_end(HWGame *g) {
    g->undo = g->noptions = 0;
    int a = hw_strength(g, 0), b = hw_strength(g, 1), first = g->series.first;
    int held = first ? hw_goal_count(g) - hw_held(g) : hw_held(g);
    int winner = -1;
    // Orders to disengage protect the surviving cadre for the next fight.
    // Check after both sides have replied, unless an army was wiped out.
    int leader = held >= g->sc->required ? first : 1 - first;
    if (!a || !b ||
        (!(g->s.turn & 1) && g->s.turn >= 6 && (a <= 11 || b <= 11) && a != b && leader == (a < b))) {
        winner = a > b ? 0 : 1;
        record(g, winner ? "Allies" : "Axis", a && b ? " withdrew from " : " eliminated at ",
               hw_location(g->series.index));
    } else if (g->s.turn == g->sc->turns)
        winner = leader;
    if (winner >= 0) {
        g->series.wins[winner]++;
        g->s.result = winner ? -1 : 1;
        record(g, winner ? "Axis" : "Allies", " won at ", hw_location(g->series.index));
        return;
    }
    g->s.turn++;
    for (int i = 0; i < FIELD_UNITS; i++)
        g->s.units[i].spent = 0;
    resume_fords(g);
}
