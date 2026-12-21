/* Linked Western Front campaign. This is part of HexCore.c, so all moves,
   attacks, bridges and undo use the same legal-order implementation. */
enum {
    PARIS,
    DUNKIRK,
    LILLE,
    SEDAN,
    REIMS,
    METZ,
    STRASBOURG,
    CHERBOURG,
    CAEN,
    LYON,
    BRUSSELS,
    ANTWERP,
    BASTOGNE,
    ROTTERDAM,
    SAAR,
    AACHEN,
    COLOGNE,
    ESSEN,
    FRANKFURT,
    HANOVER
};
int hw_rhine(const HWGame *g) {
    int count = 0;
    if (western(g))
        for (int j = SAAR; j <= HANOVER; j++)
            count += !g->s.lost[j];
    return count;
}
int hw_plan(const HWGame *g, int side) { return VALID(side, 2) ? g->s.plan[side] : -1; }
int hw_reserve(const HWGame *g, int side) { return VALID(side, 2) ? g->s.reserve[side] : 0; }
int hw_air(const HWGame *g) { return g->s.air; }
int hw_fallen(const HWGame *g) { return g->s.fallen; }
const char *hw_phase(const HWGame *g) {
    int d = hw_calendar(g);
    if (!d)
        return "";
    if (d < 19390907)
        return "Mobilization";
    if (d < 19391017)
        return "Saar offensive";
    if (d < 19400510)
        return "Phoney War";
    if (d < 19400526)
        return "Fall Gelb";
    if (d < 19400605)
        return "Dunkirk";
    if (d < 19400625)
        return "Battle of France";
    if (d < 19411211)
        return g->s.fallen ? "Battle of Britain" : "Continental resistance";
    if (d < 19421108)
        return "Cross-Channel raids";
    if (d < 19440606)
        return "Allied build-up";
    if (d < 19440725)
        return "Operation Overlord";
    if (d < 19440815)
        return "Normandy breakout";
    if (d < 19440917)
        return "Operation Dragoon";
    if (d < 19441001)
        return "Market Garden";
    if (d < 19441216)
        return "Siegfried Line";
    if (d < 19450125)
        return "Battle of the Bulge";
    if (d < 19450307)
        return "Rhineland";
    return "Beyond the Rhine";
}
const char *hw_brief(const HWGame *g) {
    int d = hw_calendar(g);
    if (!d)
        return "";
    if (g->s.result)
        return g->s.result > 0 ? "Paris, the objectives and the German bridgehead are secure."
                               : "The Allies missed one or more of their May objectives.";
    if (d < 19390907)
        return "Deploy on home soil. The Saar opens on 7 September. Belgian and Dutch forces remain "
               "neutral.";
    if (d < 19391003)
        return "Contest the Saar. The British Expeditionary Force takes the Lille sector on 3 October.";
    if (d < 19400510)
        return "Reposition before the spring offensive. Neutral borders remain closed until 10 May.";
    if (d < 19400526)
        return "The Low Countries enter the war. Defend or breach the route through Sedan to Paris.";
    if (d < 19400605)
        return "Move British units within eight hexes of Dunkirk for evacuation on 4 June.";
    if (d < 19400625)
        return "On 25 June France falls if the Axis holds Paris and at least three other French "
               "objectives.";
    if (d < 19440606)
        return g->s.fallen ? "Occupation. Prepare for the landings. Invest in air cover or bank "
                             "reserves for June 1944."
                           : "France held. Continue the land war and prepare for Allied reinforcements "
                             "in June 1944.";
    if (d < 19440725)
        return "Secure or contain the Normandy beachheads. Cherbourg and Caen anchor the coast.";
    if (d < 19440815)
        return "Break out from Normandy. The US Third Army joins on 1 August.";
    if (d < 19440917)
        return "The southern landings open a second approach via Lyon. Contest Paris and Antwerp.";
    if (d < 19441216)
        return "Fight for the Low Countries and the approaches to the Rhine.";
    if (d < 19450125)
        return "German armor attacks through the Ardennes. Hold Bastogne and the road to Antwerp.";
    return "8 May deadline. The Allies need Paris, at least 14 cities in total and three in Germany.";
}

static int west_passable(const HWGame *g, int a, int b) {
    int d = hw_calendar(g);
    if (d < 19400510 && in_low_countries(b))
        return 0;
    if ((d < 19400610 || d >= 19400625) && (owners[b] == ITALY || owners[a] == ITALY))
        return 0;
    return d >= 19390907 || owners[a] == owners[b];
}
static int west_modifier(const HWGame *g, int side) {
    int d = hw_calendar(g), air = side ? -g->s.air : g->s.air;
    int bonus = air >= 4;
    if (side && d >= 19400510 && d < 19400625)
        bonus++;
    if (side && d >= 19441216 && d < 19450101)
        bonus++;
    if (!side && d >= 19440606 && d < 19440825)
        bonus++;
    return bonus;
}
static int separation(int a, int b) {
    int dy = a / W - b / W;
    int dx = 2 * (a % W - b % W) + ((a / W) & 1) - ((b / W) & 1);
    if (dx < 0)
        dx = -dx;
    if (dy < 0)
        dy = -dy;
    return dx > dy ? (dx + dy) / 2 : dy;
}
/* Arrivals occupy the closest free land hex in the sector, never displacing
   a counter or capturing an enemy objective by administrative transfer. */
static void station(HWGame *g, int i, int center) {
    HWUnit *u = &g->s.units[i];
    for (int r = 0; r <= 12; r++) {
        for (int y = center / W - r; y <= center / W + r; y++)
            for (int x = center % W - r; x <= center % W + r; x++) {
                int p = CELL(x, y);
                if (!VALID(p, N) || owners[center] != owners[p] || separation(center, p) != r ||
                    wet(p) || terrain[p] == 'a')
                    continue;
                int j = goal_index(g, p);
                if ((j >= 0 && g->s.lost[j] != u->enemy) || hw_at(g, p) >= 0)
                    continue;
                u->pos = p;
                u->ford = -1;
                u->fordLeft = 0;
                if (!u->hp)
                    u->hp = 6;
                g->s.trail[i].count = 0;
                return;
            }
    }
}
static void transfer(HWGame *g, int group, const char *const sites[], int count) {
    int n = 0;
    for (int i = 0; i < COUNT(west); i++) {
        HWUnit *u = &g->s.units[i];
        if (u->hp && u->group == group)
            station(g, i, named(sites[n++ % count]));
    }
}
static void west_event(HWGame *g) {
    int d = hw_calendar(g);
    State *s = &g->s;
    if (d == 19390903) {
        s->reserve[0] = s->reserve[1] = 6;
        record(g, "Britain and France declare war. Army Group C guards the West.", "", "");
    }
    if (d == 19391003) {
        const char *line[] = {"Lille", "Douai", "Lens", "Arras"};
        transfer(g, BEF, line, 4);
        record(g, "British corps take over the Lille sector.", "", "");
    }
    if (d == 19391016) {
        for (int i = 0; i < COUNT(west); i++) {
            HWUnit *u = &s->units[i];
            if (u->group == DAA)
                u->group = FR9;
            if (u->group == DE5)
                u->group = DE6;
        }
        record(g, "Ardennes Detachment becomes Ninth Army. Sixth Army takes the Lower Rhine.", "", "");
    }
    if (d == 19391115) {
        const char *coast[] = {"Dunkirk", "Saint-Omer", "Calais"};
        const char *north[] = {"Maubeuge", "Valenciennes", "Avesnes", "Cambrai"};
        transfer(g, FR7, coast, 3);
        transfer(g, FR1, north, 4);
        record(g, "French First and Seventh armies deploy to the Belgian frontier.", "", "");
    }
    if (d == 19400510)
        record(g, "German offensive opens. Belgian and Dutch armies join the Allies.", "", "");
    if (d == 19400604) {
        for (int i = 0; i < COUNT(west); i++) {
            HWUnit *u = &s->units[i];
            if (u->group == BEF && u->hp && separation(u->pos, g->goal[DUNKIRK]) <= 8 &&
                !s->lost[DUNKIRK]) {
                station(g, i, named("Dover"));
                s->evacuation++;
                s->reserve[0] += 2;
            }
        }
        record(g, "Dunkirk evacuation closes. Each evacuated brigade adds two reserves.", "", "");
    }
    if (d == 19400625) {
        int captured = 0;
        for (int j = PARIS; j <= LYON; j++)
            captured += s->lost[j];
        s->fallen = s->lost[PARIS] && captured >= 4;
        for (int i = 0; i < COUNT(west); i++) {
            HWUnit *u = &s->units[i];
            if (!u->hp)
                continue;
            if (u->group == ITA || owners[u->pos] == ITALY)
                u->hp = 0;
            if (!s->fallen)
                continue;
            if (!u->enemy && owners[u->pos] != UNITED_KINGDOM)
                u->hp = 0;
            // Mobile formations and most field armies redeploy off map.
            if (u->enemy && u->group != DE1 && u->group != DE7 && u->group != DE6)
                u->hp = 0;
        }
        if (s->fallen) {
            for (int j = 0; j < SAAR; j++)
                s->lost[j] = 1;
            record(g, "Armistice. Continental armies stand down. Occupation begins.", "", "");
        } else
            record(g, "France holds. The continental front remains active.", "", "");
    }
    if (d == 19400710)
        record(g, "Air campaign begins. Choose air cover or replacements each date.", "", "");
    if (d == 19411211)
        record(g, "US enters the European war. Allied logistics expand.", "", "");
    if (d == 19420819)
        record(g, "Dieppe raid. Air superiority determines which side earns extra reserves.", "", "");
    if (d == 19421108)
        record(g, "Torch opens supply bases in North Africa. Southern landings planned.", "", "");
    if (d == 19440301) {
        // 1939 field formations release surviving cadres for the coastal army.
        if (s->fallen)
            for (int i = 0; i < COUNT(west); i++) {
                HWUnit *u = &s->units[i];
                if (u->enemy && u->hp && u->group != DE1)
                    u->hp = 0;
            }
    }
    if (d == 19440606) {
        for (int i = 0; i < COUNT(west); i++) {
            HWUnit *u = &s->units[i];
            if (u->hp && u->group == BEF && owners[u->pos] == UNITED_KINGDOM) {
                u->group = UK2;
                station(g, i, named("Ouistreham"));
            }
        }
        record(g, "Overlord. American, British and Canadian troops land in Normandy.", "", "");
    }
    int arrivals[2] = {0, 0};
    for (int i = 0; i < COUNT(west); i++)
        if (entry[i] == d) {
            HWUnit *u = &s->units[i];
            int p = CELL(west[i].x, west[i].y);
            if (d == 19440301 && !s->fallen)
                p = g->goal[AACHEN + i % 5];
            if (u->enemy && d == 19440606 && !s->fallen)
                p = g->goal[SAAR + i % 6];
            if (d == 19440801)
                p = named("Carentan");
            if (d == 19441001 && s->lost[BRUSSELS])
                p = named("Bayeux");
            if (d == 19450307 && s->lost[METZ])
                p = named("Bayeux");
            station(g, i, p);
            if (u->hp)
                arrivals[u->enemy]++;
        }
    if (d > 19390903)
        for (int side = 0; side < 2; side++)
            if (arrivals[side]) {
                char n[] = "00";
                n[0] += (char)(arrivals[side] / 10);
                n[1] += (char)(arrivals[side] % 10);
                record(g, side ? "Axis arrivals · " : "Allied arrivals · ", n, " counters");
            }
}

static int west_target(const HWGame *g, int i) {
    const HWUnit *u = &g->s.units[i];
    int d = hw_calendar(g), side = u->enemy, here = u->pos;
    if (owners[here] == UNITED_KINGDOM)
        return here;
    if (d < 19400510) {
        if (d >= 19390907 && d < 19391017 && !side && (u->group == FR3 || u->group == FR4))
            return g->goal[SAAR];
        if (side && u->group == DE1)
            return g->goal[SAAR];
        return here;
    }
    if (u->group == BEF && d >= 19400526 && d <= 19400604)
        return g->goal[DUNKIRK];
    if (side && d <= 19400624) {
        if (u->group == DE18 && !g->s.lost[ROTTERDAM])
            return g->goal[ROTTERDAM];
        if (u->group == DE6 && !g->s.lost[BRUSSELS])
            return g->goal[BRUSSELS];
        if (u->group == KLEIST || u->group == DE12 || u->group == DE4) {
            if (!g->s.lost[SEDAN])
                return g->goal[SEDAN];
            if (i % 3 == 0 && !g->s.lost[DUNKIRK])
                return g->goal[DUNKIRK];
            if (!g->s.lost[PARIS])
                return g->goal[PARIS];
        }
        if (u->group == DE16 && !g->s.lost[REIMS])
            return g->goal[REIMS];
    }
    if (!side && d < 19400625) {
        if (u->group == FR6)
            return here;
        if (u->group == FR1 || u->group == FR7 || u->group == BEF)
            return g->goal[BRUSSELS];
        if (u->group == BEL || u->group == NLD)
            return here;
        if (u->group == FR2 || u->group == FR9)
            return g->goal[SEDAN];
    }
    if (side && d >= 19441216 && d < 19450125 && (u->group == PZ5 || u->group == PZ6))
        return g->goal[g->s.lost[BASTOGNE] ? ANTWERP : BASTOGNE];
    if (side && g->s.fallen && d >= 19400625 && d < 19440606)
        return here;
    int target = here, best = INF;
    for (int j = 0; j < g->sc->goal_count; j++) {
        if (g->s.lost[j] == side)
            continue;
        int p = g->goal[j], score = separation(here, p) * 3;
        if (j == PARIS)
            score -= 10;
        if (!side && d >= 19440606 && j >= SAAR && i % 3 == 1)
            score -= 35;
        if (score < best) {
            best = score;
            target = p;
        }
    }
    // If every city is held, counterattack the nearest enemy beachhead.
    if (target == here)
        for (int k = 0; k < COUNT(west); k++) {
            const HWUnit *v = &g->s.units[k];
            if (!v->hp || v->enemy == side || owners[v->pos] == UNITED_KINGDOM)
                continue;
            int score = separation(here, v->pos);
            if (score < best) {
                best = score;
                target = v->pos;
            }
        }
    return target;
}
static void west_ai(HWGame *g, int policy, int group) {
    if (policy == HW_PASSIVE)
        return;
    int side = hw_active(g), d = hw_calendar(g);
    if (group < 0 && !g->s.planned) {
        // Balance stockpiles against air control. Hold favors replacements.
        int advantage = side ? -g->s.air : g->s.air;
        g->s.plan[side] = policy == HW_BALANCED && advantage < 3 && g->s.reserve[side] > 4;
    }
    for (int i = 0; i < COUNT(west); i++) {
        HWUnit *u = &g->s.units[i];
        if (!hw_commandable(g, i) || (group >= 0 && u->group != group))
            continue;
        int target = west_target(g, i);
        int n = hw_orders(g, i), pick = -1, best = 0;
        for (int j = 0; j < n; j++) {
            HWOrder o = g->options[j];
            int score = 0;
            if (o.kind == HW_ATTACK) {
                int hp = g->s.units[hw_at(g, o.hex)].hp;
                if (u->hp > 1 || o.value >= hp)
                    score = 1000 + o.value * 10 - hp + (hp <= o.value ? 100 : 0);
            } else if (policy == HW_BALANCED && o.kind == HW_BRIDGE && o.value)
                score = 30;
            else if (policy == HW_BALANCED && o.kind == HW_MOVE && target != u->pos) {
                int delta = separation(u->pos, target) - separation(o.hex, target);
                if (delta > 0)
                    score = delta * 50 - o.value;
                int goal = goal_index(g, o.hex);
                if (goal >= 0 && g->s.lost[goal] != side)
                    score += 90;
                if (d < 19400510 && side && owners[o.hex] != GERMANY)
                    score = 0;
            }
            if (score > best) {
                best = score;
                pick = j;
            }
        }
        if (pick >= 0)
            perform(g, i, g->options[pick]);
    }
}
static void west_end(HWGame *g) {
    State *s = &g->s;
    int side = hw_active(g), d = hw_calendar(g);
    g->undo = g->noptions = s->planned = 0;
    for (int i = 0; i < COUNT(west); i++) {
        HWUnit *u = &s->units[i];
        if (u->enemy == side) {
            if (u->hp && u->hp < 6 && !u->spent && s->reserve[side] > 0) {
                ++u->hp;
                --s->reserve[side];
            }
            u->spent = 0;
        }
    }
    if (side) {
        int change = s->plan[0] - s->plan[1];
        if (d == 19411211 || d == 19440606)
            change += 2;
        if (d == 19400510 || d == 19441216)
            change -= 2;
        s->air += change;
        if (s->air > 6)
            s->air = 6;
        if (s->air < -6)
            s->air = -6;
        for (int a = 0; a < 2; a++) {
            int bonus = (d == 19420819 && (a ? -s->air : s->air) > 0) ? 4 : 0;
            if (!a && d == 19421108)
                bonus += 8;
            int income = (s->plan[a] ? 0 : 2) + bonus + (!a && d >= 19411211);
            if (d >= 19440606 && !a && !s->lost[ANTWERP])
                income++;
            s->reserve[a] += income;
            if (s->reserve[a] > 32)
                s->reserve[a] = 32;
        }
    }
    if (s->turn == g->sc->turns) {
        s->result = (!s->lost[PARIS] && hw_held(g) >= g->sc->required && hw_rhine(g) >= 3) ? 1 : -1;
        return;
    }
    s->turn++;
    if (side)
        west_event(g);
    resume_fords(g);
}
