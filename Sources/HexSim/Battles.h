// Deterministic playability screen. Each row is a real C engine run.
// A warning invites review, it isn't a claim of historical imbalance.
typedef struct {
    int winner, attacker, turns, left, right, captures, live, returning, veterans;
    const char *warning;
} Review;
static int battle_test(HWGame *g, int mode, Review *results) {
    int wins = 0, assaults = 0, warnings = 0, contact = 0, turns = 0, carried = 0, seniors = 0;
    if (!results)
        puts(
            "battle,operation,period,sector,mission,attacker,winner,side_turns,limit,allied_start,axis_start,"
            "allied_end,axis_end,allied_moves,axis_moves,allied_attacks,axis_attacks,control_changes,"
            "survivors,returning,veterans,operation_allies,operation_axis,closing_idle_turns,review,digest");
    for (int n = 0; n < hw_battles(); n++) {
        if (!(mode || !n ? hw_battle_start(g, n) : hw_battle_next(g)) || !hw_validate(g)) {
            fprintf(stderr, "Deployment failed at %d %s\n", n + 1, hw_location(n));
            return 1;
        }
        int initial[] = {hw_strength(g, 0), hw_strength(g, 1)};
        int returning = 0, veterans = 0, live = 0, idle = 0, attack = hw_active(g);
        for (int j = 0; j < hw_count(g); j++) {
            returning += hw_survived(g, j) > 0;
            veterans += hw_max_strength(g, j) > 6;
        }
        for (int t = 0; t < hw_battle_limit(n) && !hw_result(g); t++) {
            int side = hw_active(g), before = hw_battle_moves(g, side) + hw_battle_attacks(g, side);
            int policy = mode == 2 && side != attack ? HW_HOLD : HW_BALANCED;
            if (!hw_apply(g, HW_AUTO, policy, 0) || !hw_validate(g)) {
                fprintf(stderr, "Invalid state at %d %s ply %d\n", n + 1, hw_location(n), t + 1);
                return 1;
            }
            idle = before == hw_battle_moves(g, side) + hw_battle_attacks(g, side) ? idle + 1 : 0;
        }
        if (!hw_result(g))
            return 1;
        for (int j = 0; j < hw_count(g); j++)
            live += hw_unit(g, j)->hp > 0;
        int winner = hw_result(g) < 0;
        int left = hw_battle_attacks(g, 0), right = hw_battle_attacks(g, 1);
        const char *warning =
            !(left + right)   ? "no contact"
            : !left || !right ? "one side silent"
            : idle >= 4       ? "quiet finish"
            : !hw_strength(g, 1 - winner) && hw_strength(g, winner) * 5 >= initial[winner] * 4 ? "rout"
                                                                                               : "ok";
        wins += !winner;
        assaults += winner == attack;
        contact += left && right;
        warnings += strcmp(warning, "ok") != 0;
        turns += hw_turn(g);
        carried += returning;
        seniors += veterans;
        if (results) {
            results[n] = (Review){winner, attack,    hw_turn(g), left,   right, hw_battle_captures(g),
                                  live,   returning, veterans,   warning};
            continue;
        }
        printf("%d,%s,%s,%s,%s,%s,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%u\n", n + 1,
               hw_operation(n), hw_period(n), hw_location(n), hw_mission(n), attack ? "Axis" : "Allies",
               winner ? "Axis" : "Allies", hw_turn(g), hw_battle_limit(n), initial[0], initial[1],
               hw_strength(g, 0), hw_strength(g, 1), hw_battle_moves(g, 0), hw_battle_moves(g, 1), left,
               right, hw_battle_captures(g), live, returning, veterans, hw_battle_wins(g, 0),
               hw_battle_wins(g, 1), idle, warning, hw_digest(g));
    }
    fprintf(stderr,
            "%d fights, Allies %d, Axis %d, attackers %d, mutual fire %d, flags %d, "
            "%d side turns, %d returning deployments, %d veterans\n",
            hw_battles(), wins, hw_battles() - wins, assaults, contact, warnings, turns, carried, seniors);
    return 0;
}

static const char *team(int side) { return side ? "<b class=red>Axis</b>" : "<b class=blue>Allies</b>"; }

static int battle_report(HWGame *g) {
    const int count = hw_battles(), span = hw_operation_size();
    Review *runs = calloc(3 * count, sizeof(*runs));
    if (!runs)
        return 1;
    for (int i = 0; i < 3; i++) {
        if (battle_test(g, i, runs + i * count)) {
            free(runs);
            return 1;
        }
    }
    Review *fresh = runs + count;
    int changed = 0, veterans = 0, turns = 0, exchanges = 0;
    for (int i = 0; i < count; i++) {
        changed += runs[i].winner != fresh[i].winner;
        veterans += runs[i].veterans;
        turns += runs[i].turns;
        exchanges += runs[i].left && runs[i].right;
    }
    puts("<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport "
         "content='width=device-width,initial-scale=1'><title>Hex War II · Battle results</title>"
         "<style>*{box-sizing:border-box}body{font:15px/1.5 "
         "system-ui;margin:0;background:#f6f1e2;color:#193236}"
         "header{background:#193236;color:#fbf4da;padding:32px 5%;border-bottom:4px solid #cfa253}"
         "main{margin:auto;max-width:1140px;padding:24px}h1,h2{font:700 2.15rem Georgia;margin:10px 0}"
         "h2{font-size:1.55rem;margin-top:28px}header "
         "small{letter-spacing:.18em;color:#edc483;font-weight:700}"
         "header a{background:#edc483;color:#193236;border-radius:4px;display:inline-block;padding:9px 14px}"
         "a{color:#17547e;text-underline-offset:3px;font-weight:600}p{max-width:82ch}div{overflow:auto}"
         "table{font-size:14px;border-collapse:collapse;width:100%;text-align:left;white-space:nowrap}"
         "th,td{padding:8px 10px;border-bottom:1px solid #ded5bf;font-variant-numeric:tabular-nums}"
         "th{background:#234448;color:#fffaed}td{background:#fffcf2}tr:hover td{background:#fff0cb}"
         ".red{color:#923d29}.blue{color:#14527c}summary{cursor:pointer;padding:13px;font-weight:650}"
         "details{border-bottom:1px solid #ccbfa3}details[open] summary{background:#e6ddc7}"
         "summary span{float:right}small{color:#5a675d}strong{font-size:1.13em}section{margin:0 0 32px}"
         "@media(max-width:640px){summary "
         "span{float:none;display:block}main{padding:14px}h1{font-size:1.75rem}}"
         "</style><header><small>HEX WAR II &nbsp; / &nbsp; WESTERN THEATRE</small>"
         "<h1>Computer vs computer</h1><a href='HexWar-Battles.html'>Watch the series →</a></header><main>");
    printf("<strong>%d engagements &nbsp; · &nbsp; %d linked campaigns &nbsp; · &nbsp; %d side turns</strong>"
           "<p>Both sides attacked in %d of %d linked battles. With fresh units, the winning side changed "
           "in %d. Veterans made %d appearances across the linked run.</p>",
           count, count / span, turns, exchanges, count, changed, veterans);
    puts("<div><table><thead><tr><th>Test run<th>Allied wins<th>Axis wins<th>Attacker wins<th>Review flags"
         "<th>Battle data</tr></thead><tbody>");
    const char *names[] = {"Linked · Balanced vs Balanced", "Fresh · Balanced vs Balanced",
                           "Fresh · Defender holds position"};
    const char *files[] = {"linked", "fresh", "hold"};
    for (int i = 0; i < 3; i++) {
        int blue = 0, offensive = 0, flags = 0;
        for (int j = 0; j < count; j++) {
            Review r = runs[i * count + j];
            blue += !r.winner;
            offensive += r.winner == r.attacker;
            flags += strcmp(r.warning, "ok") != 0;
        }
        printf("<tr><td>%s<td class=blue>%d<td class=red>%d<td>%d<td>%d<td>"
               "<a href='battles-%s.csv' download>CSV ↓</a></tr>",
               names[i], blue, count - blue, offensive, flags, files[i]);
    }
    puts("</tbody></table></div><p>These deterministic runs screen for stalled or one-sided play. "
         "A flag marks no combat, only one side attacking, four or more idle side turns at the end, "
         "or a wipeout with at least 80% of the winning force’s starting strength intact. "
         "These checks cannot establish balance for human players.</p>"
         "<h2>Watch a battle</h2><p>Open a campaign and select a numbered engagement. "
         "The viewer replays the linked run without overwriting your saved series. "
         "Scores show Allied wins first. Columns show linked results, with the fresh-run winner for "
         "comparison. "
         "A star marks a different winner.</p><section>");
    for (int n = 0; n < count; n += span) {
        int blue = 0;
        for (int k = n; k < n + span; k++)
            blue += !runs[k].winner;
        printf("<details%s><summary>%02d &nbsp; %s &nbsp; <small>%s</small>"
               "<span>Allies %d &nbsp; / &nbsp; Axis %d</span></summary><div><table><thead>"
               "<tr><th>Battle<th>Attacker<th>Winner<th>Fresh<th>Turns<th>Attacks<th>Captures<th>Returning"
               "<th>Veterans<th>Survivors<th>Review</tr></thead><tbody>",
               n ? "" : " open", n / span + 1, hw_operation(n), hw_period(n), blue, span - blue);
        for (int j = n; j < n + span; j++) {
            Review r = runs[j];
            printf("<tr><td><a href='HexWar-Battles.html#battle=%d'>▶ %03d &nbsp; %s · %s</a>"
                   "<td>%s<td>%s<td>%s%s<td>%d<td>%d<td>%d<td>%d<td>%d<td>%d<td>%s</tr>",
                   j + 1, j + 1, hw_location(j), hw_mission(j), team(r.attacker), team(r.winner),
                   team(fresh[j].winner), r.winner == fresh[j].winner ? "" : " ★", r.turns, r.left + r.right,
                   r.captures, r.returning, r.veterans, r.live, r.warning);
        }
        puts("</tbody></table></div></details>");
    }
    puts("</section><p>Each campaign comprises five sectors with four simulated missions per sector. "
         "Locations and formations draw on the Western Front game roster. Starting positions, unit transfers "
         "and battle outcomes are fictionalized for play.</p></main></html>");
    free(runs);
    return ferror(stdout) != 0;
}
