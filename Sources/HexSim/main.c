#include "HexCore.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Trace.h"
#include "Battles.h"

static const char *policies[] = {"balanced", "hold", "passive"};

static int matches(const char *request, const char *value) {
    return !strcmp(request, "all") || !strcmp(request, value);
}

static void opening(HWGame *g) {
    puts("side,command,army,counter,type,sector,hex_column,hex_row");
    for (int i = 0; i < hw_count(g); i++) {
        const HWUnit *u = hw_unit(g, i);
        if (!u->hp)
            continue;
        printf("%s,%s,%s,%s,%s,%s,%d,%d\n",
               hw_neutral(g, i) ? "Neutral"
               : u->enemy       ? "Axis"
                                : "Allies",
               hw_command(u->group), hw_group_name(u->group), hw_name(g, i), hw_role_name(u->role),
               hw_sector(g, i), u->pos % hw_columns() + 1, u->pos / hw_columns() + 1);
    }
}

static int simulate(HWGame *g, int scenario, int allies, int axis, int repeat, int detailed, int trace) {
    Trace t = {0};
    unsigned int expected = 0;
    for (int run = 1; run <= repeat; run++) {
        if (!hw_start(g, scenario))
            return 1;
        if(trace && !trace_open(&t,g)) return 1;
        for (int turn = 1; turn <= hw_limit(scenario); turn++) {
            int side = hw_active(g), date = hw_calendar(g);
            const char *phase = hw_phase(g);
            if (!hw_apply(g, HW_AUTO, side ? axis : allies, 0) || !hw_validate(g))
                return 1;
            if(trace) trace_step(&t,g,date,turn,side);
            int strength[2] = {0, 0};
            for (int j = 0; j < hw_count(g); j++) {
                const HWUnit *u = hw_unit(g, j);
                strength[u->enemy] += u->hp;
            }
            if (detailed) {
                printf("%04d-%02d-%02d,%s,%d,%s,%s,%s,%d,%d,%d,%s,%d,%d,%d,%d,%d,%d,%d,%u\n",
                       date / 10000, (date / 100) % 100, date % 100, phase, turn,
                       side ? "Axis" : "Allies", policies[allies], policies[axis], run, hw_held(g),
                       hw_rhine(g), hw_lost(g, 0) ? "Axis" : "Allies", hw_strength(g, 0),
                       hw_strength(g, 1), hw_reserve(g, 0), hw_reserve(g, 1), hw_air(g), hw_fallen(g),
                       hw_result(g), hw_digest(g));
            } else {
                printf("%s,%s,%d,%d,%d,%d,%d,%d,%u\n", hw_id(scenario), policies[allies], run, turn,
                       hw_held(g), strength[0], strength[1], hw_result(g), hw_digest(g));
            }
            if (hw_result(g))
                break;
        }
        if (!hw_result(g) || (run > 1 && expected != hw_digest(g)))
            return 1;
        expected = hw_digest(g);
        if(trace && trace_close(&t)) return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "battles")) {
        const char *mode = argc > 2 ? argv[2] : "linked";
        int m = !strcmp(mode, "linked") ? 0 : !strcmp(mode, "fresh") ? 1 : !strcmp(mode, "hold") ? 2
                                           : !strcmp(mode, "report") ? 3 : -1;
        if (argc > 3 || m < 0) {
            fprintf(stderr, "Usage: hexsim battles [linked|fresh|hold|report]\n");
            return 2;
        }
        HWGame *game = hw_create();
        if (!game)
            return 1;
        int error = m == 3 ? battle_report(game) : battle_test(game, m, NULL);
        hw_destroy(game);
        return error;
    }
    const char *scenario = argc > 1 ? argv[1] : "all", *policy = argc > 2 ? argv[2] : "all";
    int detailed = !strcmp(scenario, "west"), runs = 0;
    int trace = detailed && !strcmp(policy, "trace");
    if(trace && argc!=3) return 2;
    if(trace) policy="balanced";
    char *end = NULL;
    long repeat = argc > 3 ? strtol(argv[3], &end, 10) : 1;
    if ((end && *end) || repeat < 1 || repeat > 10000 || argc > (detailed ? 5 : 4))
        return 2;
    HWGame *g = hw_create();
    if (!g)
        return 1;
    if (detailed && !strcmp(policy, "roster")) {
        for (int s = 0; s < hw_scenarios(); s++)
            if (hw_campaign(s) && hw_start(g, s))
                opening(g);
        hw_destroy(g);
        return 0;
    }
    if (detailed)
        puts("date,phase,turn,acting_side,allied_policy,axis_policy,run,allied_cities,german_cities_"
             "held_by_allies,paris,allied_strength,axis_strength,allied_reserves,axis_reserves,air,"
             "armistice,result,digest");
    else
        puts("scenario,policy,run,turn,held,friendly_strength,opposing_strength,result,digest");
    for (int s = 0; s < hw_scenarios(); s++) {
        if (!matches(scenario, hw_id(s)))
            continue;
        for (int a = 0; a < 3; a++)
            if (matches(policy, policies[a])) {
                for (int b = 0; b < 3; b++) {
                    if (argc > 4 ? !matches(argv[4], policies[b]) : a != b)
                        continue;
                    if (simulate(g, s, a, b, (int)repeat, detailed, trace)) {
                        hw_destroy(g);
                        return 1;
                    }
                    runs++;
                }
            }
    }
    hw_destroy(g);
    if (!runs)
        fprintf(stderr, "Usage: hexsim [all|west|saar|convoy|carentan] [all|balanced|hold|passive] "
                        "[repeat] [axis policy for west]\n       hexsim west trace\n");
    return runs ? 0 : 2;
}
