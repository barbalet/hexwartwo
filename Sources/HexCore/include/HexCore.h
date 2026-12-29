#ifndef HEX_CORE_H
#define HEX_CORE_H
#ifdef __cplusplus
extern "C" {
#endif

/* All coordinates and indices are zero based. Each game owns its scratch
   space, order history and convoy routes. Entries returned by pointer are
   borrowed until the next operation on the game. */
typedef struct HWGame HWGame;
enum { HW_MOVE = 1, HW_ATTACK, HW_BRIDGE, HW_SAIL, HW_END, HW_AUTO, HW_GROUP, HW_PLAN, HW_NEXT_BATTLE };
enum { HW_INFANTRY, HW_CAVALRY, HW_ARMOR, HW_PARACHUTE, HW_GLIDER, HW_MOTORIZED };
enum { HW_BALANCED, HW_HOLD, HW_PASSIVE };
typedef struct {
    int pos, hp, spent, enemy, role, group, target, destination, remaining;
    /* A land unit with fordLeft > 0 is committed to the opposite bank.
       fordLeft is the unpaid cost in whole MP, including terrain. */
    int ford, fordLeft;
} HWUnit;
typedef struct {
    /* HW_MOVE values count half-points. Up to five intermediate cells
       precede the destination, padded with -1. A move over the allowance
       starts a multi-turn ford. Other actions use whole units. */
    int kind, hex, value, via[5], roadSteps;
} HWOrder;

int hw_map_bytes(unsigned char *dst, int capacity);
const char *hw_map_owners(void);
const char *hw_map_terrain(void);
/* 96 x 96 RGBA pixels, transparent outside a point-up hexagon. */
const unsigned char *hw_broken_icon(void);
int hw_columns(void);
int hw_rows(void);
int hw_neighbor(int hex, int direction);
int hw_terrain(int hex);
const char *hw_country(int hex);
int hw_roads(int hex);
int hw_rivers(int hex);
int hw_sites(void);
int hw_site_hex(int site);
int hw_site_rank(int site);
const char *hw_site_name(int site);
const char *hw_place(int hex);

int hw_scenarios(void);
/* The battle series is a separate catalog. IDs are zero based. Fresh starts
   isolate one fight. Seek reconstructs earlier AI results in this operation.
   Next uses the actual survivors and requires a completed fight. */
int hw_battles(void);
int hw_operation_size(void);
const char *hw_operation(int battle);
const char *hw_period(int battle);
const char *hw_location(int battle);
const char *hw_mission(int battle);
const char *hw_objective(int battle);
int hw_battle_limit(int battle); /* side turns */
int hw_battle_start(HWGame *game, int battle);
int hw_battle_seek(HWGame *game, int battle);
int hw_battle_next(HWGame *game);
int hw_battle(const HWGame *game); /* -1 outside the series */
int hw_battle_wins(const HWGame *game, int side);
int hw_battle_attacks(const HWGame *game, int side);
int hw_battle_moves(const HWGame *game, int side);
int hw_battle_captures(const HWGame *game);
int hw_survived(const HWGame *game, int unit);
int hw_max_strength(const HWGame *game, int unit);
int hw_lineage(const HWGame *game, int unit); /* unique within an operation */
const char *hw_id(int scenario);
const char *hw_title(int scenario);
const char *hw_date(int scenario);
const char *hw_side(int scenario, int enemy);
int hw_limit(int scenario);
int hw_speed(int scenario);
int hw_required(int scenario);
const char *hw_role_name(int role);
const char *hw_group_name(int group);
const char *hw_command(int group);
const char *hw_badge(int group);
HWGame *hw_create(void);
void hw_destroy(HWGame *game);
int hw_start(HWGame *game, int scenario);
int hw_scenario(const HWGame *game); /* -1 in the separate battle series */
int hw_turn(const HWGame *game);
/* Campaign dates have an Allied turn followed by an Axis turn.
   The enemy field is a fixed allegiance (0 blue, 1 red). */
int hw_campaign(int scenario);
const char *hw_sector(const HWGame *game, int unit);
int hw_active(const HWGame *game);
int hw_calendar(const HWGame *game); /* YYYYMMDD, or 0 for a short scenario */
int hw_commandable(const HWGame *game, int unit);
int hw_neutral(const HWGame *game, int unit);
int hw_control(const HWGame *game, int goal);  /* -1 for a neutral objective */
int hw_strength(const HWGame *game, int side); /* strength of fielded forces */
int hw_air(const HWGame *game);                /* air superiority, positive for Allies */
int hw_reserve(const HWGame *game, int side);
int hw_plan(const HWGame *game, int side);
int hw_fallen(const HWGame *game);
int hw_rhine(const HWGame *game);
const char *hw_phase(const HWGame *game);
const char *hw_brief(const HWGame *game);
int hw_result(const HWGame *game); /* -1 defeat, 0 ongoing, 1 victory */
int hw_sailed(const HWGame *game);
int hw_count(const HWGame *game);
const HWUnit *hw_unit(const HWGame *game, int unit);
const char *hw_name(const HWGame *game, int unit);
int hw_at(const HWGame *game, int hex);
int hw_goal_count(const HWGame *game);
int hw_goal(const HWGame *game, int index);
int hw_lost(const HWGame *game, int index);
int hw_held(const HWGame *game);
int hw_broken(const HWGame *game, int a, int b);
int hw_broken_count(const HWGame *game);
int hw_voyage(HWGame *game, int from, int to);
int hw_leg(const HWGame *game, int unit, int index);
/* Most recent land order, including all intermediate steps. */
int hw_trail(const HWGame *game, int unit, int index);
int hw_report_count(const HWGame *game);
const char *hw_report(const HWGame *game, int index);
/* Each call to hw_orders replaces the previous order list. */
int hw_allowance(const HWGame *game, int unit); /* whole movement points */
int hw_orders(HWGame *game, int unit);
const HWOrder *hw_option(const HWGame *game, int index);
/* END commits a turn. AUTO plays remaining orders and commits the turn,
   using the policy specified in the unit slot. GROUP issues balanced orders
   to the friendly formation in the unit slot without ending the turn.
   PLAN sets the active command's standing priority (0 supply, 1 air) in
   the unit slot. On campaign turns END and AUTO hand off to the other side. */
int hw_apply(HWGame *game, int kind, int unit, int hex);
int hw_undo(HWGame *game);
int hw_can_undo(const HWGame *game);
int hw_validate(const HWGame *game);
unsigned int hw_digest(const HWGame *game);
#ifdef __cplusplus
}
#endif
#endif
