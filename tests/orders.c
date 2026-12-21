/* Reproducible stress test of mixed manual and automated orders. */
#include "HexCore.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void map_checks(void) {
    int roads = 0, rivers = 0, bridges = 0;
    for (int p = 0; p < hw_columns() * hw_rows(); p++) {
        for (int k = 0; k < 6; k++) {
            int q = hw_neighbor(p, k), r = 1 << k, rev = 1 << ((k + 3) % 6);
            if (q < 0) {
                assert(!((hw_roads(p) | hw_rivers(p)) & r));
                continue;
            }
            assert(hw_neighbor(q, (k + 3) % 6) == p);
            assert(!!(hw_roads(p) & r) == !!(hw_roads(q) & rev));
            assert(!!(hw_rivers(p) & r) == !!(hw_rivers(q) & rev));
            roads += !!(hw_roads(p) & r);
            rivers += !!(hw_rivers(p) & r);
            bridges += !!(hw_roads(p) & hw_rivers(p) & r);
        }
    }
    assert(roads == 2 * 9445 && rivers == 2 * 5299 && bridges == 2 * 426 && hw_sites() == 644);
    const unsigned char *icon = hw_broken_icon();
    assert(icon[3] == 0 && icon[4 * (48 * 96 + 48) + 3] == 255);
}

static void river_orders(HWGame *g) {
    int scenario = 0;
    while (scenario < hw_scenarios() && !hw_campaign(scenario))
        scenario++;
    for (int i = 5; i <= 6; i++) {
        int bank = i == 5 ? 41390 : 45585, cost = i == 5 ? 4 : 5;
        assert(hw_start(g, scenario));
        const HWUnit *u = hw_unit(g, i);
        int origin = u->pos;
        unsigned before = hw_digest(g);
        int n = hw_orders(g, i), found = 0;
        for (int j = 0; j < n; j++) {
            const HWOrder *order = hw_option(g, j);
            if (order->kind == HW_MOVE && order->hex == bank)
                found = order->value;
        }
        assert(found == cost * 2);
        assert(hw_apply(g, HW_MOVE, i, bank));
        assert(hw_undo(g) && before == hw_digest(g));
        assert(hw_apply(g, HW_MOVE, i, bank));
        for (int remaining = cost - 2; remaining > 0; remaining -= 2) {
            assert(u->pos == origin && u->fordLeft == remaining && u->ford == bank);
            assert(!hw_commandable(g, i));
            assert(hw_apply(g, HW_END, 0, 0));
            assert(u->pos == origin && u->fordLeft == remaining);
            assert(hw_apply(g, HW_END, 0, 0));
        }
        assert(u->pos == bank && !u->fordLeft && !hw_commandable(g, i));
    }
    assert(!strcmp(hw_id(0), "saar") && hw_start(g, 0));
    const int a = hw_unit(g, 0)->pos, b = hw_unit(g, 6)->pos;
    assert(hw_apply(g, HW_BRIDGE, 0, b) && hw_broken(g, b, a));
    assert(hw_apply(g, HW_BRIDGE, 6, a) && !hw_broken_count(g));
    assert(hw_undo(g) && hw_broken(g, a, b));
    assert(hw_undo(g) && !hw_broken_count(g));
}

static unsigned seed = 19390901u;
static int choice(int n) {
    seed = 1664525u * seed + 1013904223u;
    return (int)((seed >> 8) % (unsigned)n);
}

int main(void) {
    HWGame *g = hw_create();
    assert(g);
    map_checks();
    river_orders(g);
    int total = 0, decisions = 0;
    for (int s = 0; s < hw_scenarios(); s++) {
        for (int run = 0; run < (hw_campaign(s) ? 4 : 100); run++) {
            assert(hw_start(g, s));
            for (int t = 1; !hw_result(g); t++) {
                assert(t <= hw_limit(s));
                assert(!hw_apply(g, HW_MOVE, -1, -1));
                assert(!hw_apply(g, HW_AUTO, 3, 0));
                const int start = choice(hw_count(g));
                for (int k = 0; k < hw_count(g); k++) {
                    int i = (start + k) % hw_count(g);
                    int n = hw_orders(g, i);
                    if (!n || choice(5) == 0)
                        continue;
                    HWOrder a = *hw_option(g, choice(n));
                    unsigned before = hw_digest(g);
                    assert(hw_apply(g, a.kind, i, a.hex));
                    assert(hw_validate(g) && hw_unit(g, i)->spent);
                    assert(!hw_apply(g, a.kind, i, a.hex));
                    unsigned after = hw_digest(g);
                    assert(hw_undo(g) && hw_digest(g) == before);
                    assert(hw_apply(g, a.kind, i, a.hex) && hw_digest(g) == after);
                    decisions++;
                }
                assert(hw_apply(g, HW_AUTO, choice(3), 0));
                assert(!hw_undo(g) && hw_validate(g));
            }
            assert(!hw_apply(g, HW_END, 0, 0));
            total++;
        }
    }
    hw_destroy(g);
    printf("%d mixed games and %d order/undo/replay checks passed.\n", total, decisions);
}
