/* Additional CSVs for a single western campaign. Run from the output directory. */
#include "HexCore.h"
#include <stdio.h>
#include <string.h>
enum { TRACE_GOALS = 20 };
typedef struct {
    FILE *changes, *positions;
    int control[TRACE_GOALS], guards[TRACE_GOALS];
} Trace;
static const char *owner(int i) {
    return i == -2 ? "Empty" : i == -1 ? "Neutral" : i ? "Axis" : "Allies";
}
static int occupant(const HWGame *g, int j) {
    int i = hw_at(g, hw_goal(g, j));
    return i < 0 ? -2 : hw_neutral(g, i) ? -1 : hw_unit(g, i)->enemy;
}
static void date_field(FILE *f, int d) {
    fprintf(f, "%04d-%02d-%02d", d / 10000, d / 100 % 100, d % 100);
}
static int trace_open(Trace *t, const HWGame *g) {
    if (hw_goal_count(g) != TRACE_GOALS)
        return 0;
    t->changes = fopen("control-changes.csv", "w");
    t->positions = fopen("objective-control.csv", "w");
    if (!t->changes || !t->positions)
        return 0;
    fprintf(t->changes, "date,turn,objective,previous_control,new_control,cause,counter_side_before,"
                        "counter_side_after\n");
    fprintf(t->positions,
            "action_date,turn,acting_side,state_date,allied_counters,axis_counters,neutral_counters,BEF_"
            "in_Britain,broken_bridges,occupied_objectives,pending_fords");
    for (int j = 0; j < TRACE_GOALS; j++) {
        t->control[j] = hw_control(g, j);
        t->guards[j] = occupant(g, j);
        fprintf(t->positions, ",%s", hw_place(hw_goal(g, j)));
    }
    return fprintf(t->positions, "\n") > 0;
}
static void trace_step(Trace *t, const HWGame *g, int d, int turn, int side) {
    int next = hw_calendar(g), occupied = 0, counts[3] = {0}, evac = 0, pending = 0;
    for (int i = 0; i < hw_count(g); i++) {
        const HWUnit *u = hw_unit(g, i);
        if (!u->hp)
            continue;
        counts[hw_neutral(g, i) ? 2 : u->enemy]++;
        if (!strcmp(hw_badge(u->group), "BEF") && !strcmp(hw_country(u->pos), "United Kingdom"))
            evac++;
        pending += u->fordLeft > 0;
    }
    for (int j = 0; j < TRACE_GOALS; j++) {
        int old = t->control[j], now = hw_control(g, j), guard = occupant(g, j);
        occupied += guard != -2;
        if (old != now) {
            int peace = next == 19400625 && d != next && hw_fallen(g);
            int event = old < 0 || peace || now != side;
            date_field(t->changes, event ? next : d);
            fprintf(t->changes, ",%d,%s,%s,%s,%s,%s,%s\n", turn, hw_place(hw_goal(g, j)), owner(old),
                    owner(now),
                    old < 0       ? "Entry into war"
                    : peace       ? "Armistice"
                    : now != side ? "Ford completed"
                                  : "Capture",
                    owner(t->guards[j]), owner(guard));
        }
        t->control[j] = now;
        t->guards[j] = guard;
    }
    FILE *f = t->positions;
    date_field(f, d);
    fprintf(f, ",%d,%s,", turn, owner(side));
    date_field(f, next);
    fprintf(f, ",%d,%d,%d,%d,%d,%d,%d", counts[0], counts[1], counts[2], evac, hw_broken_count(g),
            occupied, pending);
    for (int j = 0; j < TRACE_GOALS; j++)
        fprintf(f, ",%s", owner(t->control[j]));
    fputc('\n', f);
}
static int trace_close(Trace *t) {
    int failed = ferror(t->positions) || ferror(t->changes);
    failed |= fclose(t->positions) != 0;
    failed |= fclose(t->changes) != 0;
    return failed;
}
