/* The rooms' objects and their random encounters. */
#include <stddef.h>
#include "battle.h"
#include "event.h"
#include "events.h"
#include "game.h"
#include "hotland.h"
#include "monsters.h"
#include "newhome.h"
#include "ruins.h"
#include "snowdin.h"
#include "waterfall.h"
#include "world.h"

void room_setup(int room, int from) {
  ruins1_setup(room, from);
  ruins2_setup(room, from);
  ruins3_setup(room, from);
  snow1_setup(room, from);
  snow2_setup(room, from);
  town_setup(room, from);
  wf1_setup(room, from);
  wf2_setup(room, from);
  wf3_setup(room, from);
  ht1_setup(room, from);
  ht2_setup(room, from);
  ht3_setup(room, from);
  res_setup(room, from);
  core_setup(room, from);
  nh_setup(room, from);
}

/* each frame Frisk can walk: what a room watches (a rock on its switch, a cracked floor) */
void room_update(void) {
  if (g_room==ROOM_RUINS9) ruins2_update();
  if (g_room==ROOM_BALLGAME) snow1_update();
  if (g_room>=ROOM_SNOWDIN1 && g_room<ROOM_WF1) snow2_update();
  if (world_room_info()->area==AREA_WATERFALL) wf1_update();
  if (g_room>=ROOM_WF_LANTERN && g_room<=ROOM_HT_ENTRANCE) wf3_update();
  if (world_room_info()->area==AREA_HOTLAND) ht1_update();
  if (g_room>=ROOM_HT_HOTDOG && g_room<=ROOM_HT_COREVIEW2) ht2_update();
  if (g_room==ROOM_HT_TILES) ht3_update();
  if (world_room_info()->area==AREA_CORE) core_update();
}

/* what a room draws on its floor, under everything (world.c) */
void room_draw_floor(void) {
  if (g_room==ROOM_TORHOUSE3) ruins3_draw();
  if (g_room==ROOM_ELECMAZE) snow1_draw();
  if (g_room>=ROOM_SNOWDIN1 && g_room<ROOM_WF1) snow2_draw();
  if (world_room_info()->area==AREA_HOTLAND) ht1_draw();
  if (g_room>=ROOM_HT_HOTDOG && g_room<=ROOM_HT_COREVIEW2) ht2_draw();
  if (g_room==ROOM_HT_TILES) ht3_draw();
  if (world_room_info()->area==AREA_CORE) core_draw();
}

/* what a room draws over everything (a clock) */
void room_draw_top(void) {
  if (g_room==ROOM_HT_NEWS) ht2_draw_top();
  if (g_room==ROOM_HT_TILES) ht3_draw_top();
}

/* a pushed rock that may go where Frisk can't (a bridge seed into the water), and what happens once it has */
bool room_rock_enters(Obj *o, int x, int y) { return wf_seed_enters(o, x, y); }
void room_rock_moved(Obj *o) { wf_seed_moved(o); }

int room_speed(int x, int y) { return g_room==ROOM_HT_LAIR ? ht3_speed(x, y) : 3; }

bool room_ice(int x, int y) {
  const RoomInfo *ri = world_room_info();
  if (!ri || !ri->ice) return false;
  int cx = (x - ri->x) >> 2, cy = (y - ri->y) >> 2;
  if (cx < 0 || cy < 0 || cx >= ri->cw || cy >= ri->ch) return false;
  return ut_ice_row(ri, cy)[cx >> 3] >> (cx & 7) & 1;
}

/* random encounters: a room's formations and how many steps between them (the game counts its steps,
 * then a "!" shows over Frisk) */
typedef struct {
  uint8_t room;
  uint8_t forms[6];
  uint8_t n;
} Encounters;
static const Encounters enc[] = {
  {ROOM_RUINS7, {FORM_FROGGIT, FORM_WHIMSUN}, 2},
  {ROOM_RUINS8, {FORM_FROGGIT, FORM_WHIMSUN}, 2},
  {ROOM_RUINS9, {FORM_FROGGIT, FORM_WHIMSUN}, 2},
  {ROOM_RUINS10, {FORM_FROGGIT, FORM_WHIMSUN, FORM_FROGGIT_WHIMSUN, FORM_FROGGIT2, FORM_MOLDSMAL}, 5},
  {ROOM_RUINS11, {FORM_FROGGIT_WHIMSUN, FORM_FROGGIT2, FORM_MOLDSMAL, FORM_MOLDSMAL2, FORM_MOLDSMAL3}, 5},
  {ROOM_RUINS15, {FORM_LOOX, FORM_VEGETOID, FORM_LOOX_VEG_MIGOSP, FORM_VEGETOID_MIGOSP, FORM_MOLDSMAL_MIGOSP, FORM_LOOX2}, 6},
  {ROOM_RUINS16, {FORM_LOOX, FORM_VEGETOID, FORM_MOLDSMAL_MIGOSP, FORM_VEGETOID2}, 4},
  {ROOM_RUINS17A, {FORM_LOOX, FORM_VEGETOID, FORM_MOLDSMAL_MIGOSP}, 3},
  {ROOM_RUINS17B, {FORM_LOOX, FORM_VEGETOID, FORM_MOLDSMAL_MIGOSP}, 3},
  {ROOM_RUINS17C, {FORM_LOOX, FORM_VEGETOID, FORM_MOLDSMAL_MIGOSP}, 3},
  {ROOM_RUINS17D, {FORM_LOOX, FORM_VEGETOID, FORM_MOLDSMAL_MIGOSP}, 3},
};
static int steps_left = 120;
bool g_no_encounters;   /* (the tests' --noenc) */

void encounter_step(void) {
  if (!pl.moving || g_no_encounters) return;
  const Encounters *e = NULL;
  for (unsigned i = 0; i < sizeof enc / sizeof enc[0]; i++)
    if (enc[i].room == g_room) e = &enc[i];
  /* Snowdin's and Waterfall's are snowmon.c's and wfmon.c's (who comes depends on what's happened) */
  if (!e && g_room<ROOM_SNOWDIN1) return;
  int snow = e ? -1 : snow_encounter(g_room);
  if (!e && snow < 0) snow = wf_encounter(g_room);
  if (!e && snow < 0) return;
  steps_left -= 1 + g_walk_fast;   /* (walking fast: as many steps for the way) */
  if (steps_left > 0) return;
  steps_left = 100 + rnd_n(200);
  event_start(EV_ENCOUNTER, NULL);
  event_cur_arg(e ? e->forms[rnd_n(e->n)] : snow);
}
