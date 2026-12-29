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

static void battle_checks(HWGame *g) {
    assert(hw_battles() == 400 && hw_operation_size() == 20);
    assert(!hw_battle_next(g) && !hw_battle_start(g, -1) && !hw_battle_start(g, hw_battles()));
    int ids[10] = {0}, xp[10] = {0}, strength[10] = {0};
    int retired[256] = {0}, veterans = 0, replacements = 0;
    assert(hw_battle_start(g, 0));
    for (int n = 0; n < hw_battles(); n++) {
        if (n)
            assert(hw_battle_next(g));
        assert(hw_battle(g) == n && hw_scenario(g) == -1 && hw_count(g) == 10);
        assert(hw_battle_wins(g, 0) + hw_battle_wins(g, 1) == n % hw_operation_size());
        assert(!hw_battle_next(g) && hw_validate(g));
        if (!(n % hw_operation_size()))
            memset(retired, 0, sizeof(retired));
        for (int i = 0; i < 10; i++) {
            int id = hw_lineage(g, i), cap = hw_max_strength(g, i);
            assert(id > 0 && id < 256 && !retired[id]);
            int returning = n % hw_operation_size() && strength[i];
            if (returning) {
                assert(id == ids[i] && hw_survived(g, i) == xp[i] + 1);
                assert(hw_unit(g, i)->hp == (strength[i] + 2 > cap ? cap : strength[i] + 2));
            } else {
                assert(!hw_survived(g, i) && cap == 6 && hw_unit(g, i)->hp == 6);
                replacements += n % hw_operation_size() != 0;
            }
            ids[i] = id;
            xp[i] = hw_survived(g, i);
            assert(cap == 6 + (xp[i] >= 2) + (xp[i] >= 4));
            veterans += cap == 8;
        }
        for (int t = 0; !hw_result(g); t++) {
            assert(t < hw_battle_limit(n));
            int side = hw_active(g);
            for (int i = 0; i < 10; i++) {
                if (!hw_orders(g, i))
                    continue;
                HWOrder opt = *hw_option(g, 0);
                unsigned before = hw_digest(g);
                assert(hw_apply(g, opt.kind, i, opt.hex) && hw_validate(g));
                assert(hw_undo(g) && before == hw_digest(g));
                break;
            }
            assert(hw_apply(g, HW_AUTO, HW_BALANCED, 0) && hw_validate(g));
            assert(hw_result(g) || hw_active(g) != side);
        }
        assert(hw_battle_attacks(g, 0) && hw_battle_attacks(g, 1));
        for (int i = 0; i < 10; i++) {
            strength[i] = hw_unit(g, i)->hp;
            if (!strength[i])
                retired[ids[i]] = 1;
        }
    }
    assert(!hw_battle_next(g) && veterans > 0 && replacements > 0);
    assert(hw_start(g, 0) && hw_battle(g) == -1 && !hw_battle_next(g));
    puts("400 battles passed survivor, replacement, promotion, command and operation reset checks.");
}

int main(void) {
    HWGame *g = hw_create();
    assert(g);
    map_checks();
    river_orders(g);
    battle_checks(g);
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
