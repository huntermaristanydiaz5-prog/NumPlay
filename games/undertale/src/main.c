#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")   /* not drawn every frame: smaller over faster */
#endif
/* Undertale for the NumWorks calculator.
 *
 * Inspired by Undertale by Toby Fox, not affiliated with him.
 * Made as part of NumPlay. */
#include "game.h"
#ifdef __TICE__
#include "world.h"
#endif
#include "gfx.h"
#include "plat.h"
#include "res.h"

#ifndef HOST
#ifndef NP_PORT /* (another target: platform/port.mk names the app) */
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Undertale";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif
extern const uint8_t ut_data[];

uint32_t perf_frames __attribute__((used));   /* read by tools/emu.py */
uint32_t perf_updates __attribute__((used));

int main(void) {
  static uint16_t band[SCREEN_W * GFX_BAND];   /* (here: on the stack, out of the RAM apps get) */
  gfx_set_band_memory(band);
  plat_begin();
#ifdef __TICE__
  if (!ut_mount()) return plat_end();
#else
  ut_bin = ut_data;
#endif
  game_init();
#ifdef __TICE__
  /* Time is in thirds of a millisecond. Simulation stays at 30 Hz.
     Interpolate only nearby walking poses, never hits, menus or warps. */
  uint32_t next=plat_millis()*3, present=next;
  int px=0,py=0,cx=0,cy=0;
  bool walking=false;
  while(g_running){
    uint32_t now=plat_millis()*3;
    if((int32_t)(now-present)<0){plat_sleep(1);continue;}
    int n=0;
    while((int32_t)(now-next)>=0 && n<2 && g_running){
      int room=g_room;
      bool world=g_mode==MODE_WORLD && !g_shake && !g_fade;
      px=pl.x;py=pl.y;cx=cam_x;cy=cam_y;
      game_frame(plat_keys());
      walking=world && g_mode==MODE_WORLD && room==g_room && !g_shake && !g_fade &&
        !pl.hidden && (px!=pl.x || py!=pl.y) && abs_i(pl.x-px)<=8 &&
        abs_i(pl.y-py)<=8 && abs_i(cx-cam_x)<=8 && abs_i(cy-cam_y)<=8;
      ++perf_updates;next+=100;n++;
    }
    if(!g_running)break;
    if((int32_t)(now-next)>600)next=now+100;
    if(walking && n<2 && (int32_t)(now-present)<24){
      int x=pl.x,y=pl.y,u=cam_x,v=cam_y;
      int weight=(int)(next-now);
      pl.x=x+(px-x)*weight/100;pl.y=y+(py-y)*weight/100;
      cam_x=u+(cx-u)*weight/100;cam_y=v+(cy-v)*weight/100;
      game_draw();
      pl.x=x;pl.y=y;cam_x=u;cam_y=v;
      present+=75;
    }else{
      if(!n){present=next;continue;}
      game_draw();
      present=next;
    }
    ++perf_frames;
  }
#else
  uint32_t next = plat_millis() * 3;   /* in thirds of a millisecond: 100 per frame, as the game's 30 a second */
  while (g_running) {
    /* the game's frames: drawn when caught up (at most 2 updates per drawing) */
    int n = 0;
    uint32_t now = plat_millis() * 3;
    while ((int32_t)(now - next) >= 0 && n < 2 && g_running) {
      game_frame(plat_keys());
      perf_updates++;
      next += 100;
      n++;
    }
    if (!g_running) break;
    if ((int32_t)(now - next) > 600) next = now;   /* far behind: do not rush */
    if (n) {
      game_draw();
      perf_frames++;
    } else
      plat_sleep(1);
  }
#endif
  return plat_end();
}
#endif
