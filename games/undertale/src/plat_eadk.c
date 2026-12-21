/* The calculator: EADK display, keyboard, time and files. */
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../common/np_saves.h"
#include "plat.h"

#define KEY(k) ((uint64_t)1 << (k))

uint32_t plat_keys(void) {
  uint64_t k = eadk_keyboard_scan();
  uint32_t r = 0;
  if (k & (KEY(eadk_key_left) | KEY(eadk_key_four))) r |= K_LEFT;
  if (k & (KEY(eadk_key_right) | KEY(eadk_key_six))) r |= K_RIGHT;
  if (k & (KEY(eadk_key_up) | KEY(eadk_key_eight))) r |= K_UP;
  if (k & (KEY(eadk_key_down) | KEY(eadk_key_two))) r |= K_DOWN;
  if (k & (KEY(eadk_key_ok) | KEY(eadk_key_exe) | KEY(eadk_key_five))) r |= K_Z;
  if (k & (KEY(eadk_key_back) | KEY(eadk_key_backspace))) r |= K_X;
  if (k & (KEY(eadk_key_toolbox) | KEY(eadk_key_shift) | KEY(eadk_key_var))) r |= K_C;
  if (k & KEY(eadk_key_home)) r |= K_HOME;
  if (k) r |= K_ANY;
  return r;
}

uint32_t plat_millis(void) { return (uint32_t)eadk_timing_millis(); }
void plat_sleep(uint32_t ms) { eadk_timing_msleep(ms); }
#ifdef __TICE__
#include <graphx.h>
#include <string.h>
/* Only the visible page is drawn. The second page belongs to blk.c. */
static uint8_t index332(uint16_t c) {
  return ((c >> 8) & 224) | ((c >> 6) & 28) | ((c >> 3) & 3);
}
static void ce_start(void) {
  gfx_Begin();
  gfx_SetDrawScreen();
  for (unsigned i=0; i<256; ++i) {
    unsigned r=(i>>5)*31/7, g=((i>>2)&7)*31/7, b=(i&3)*31/3;
    gfx_palette[i]=gfx_RGBTo1555(r*255/31,g*255/31,b*255/31);
  }
  gfx_FillScreen(0);
}
void plat_push(int x,int y,int w,int h,const uint16_t *px) {
  if (x<0 || y<0 || w<=0 || h<=0 || x+w>320 || y+h>240) return;
  for (int j=0;j<h;++j) {
    uint8_t *row=gfx_vram+(y+j)*320+x;
    for (int i=0;i<w;++i) row[i]=index332(*px++);
  }
}
void plat_fill(int x,int y,int w,int h,uint16_t c) {
  if (x<0 || y<0 || w<=0 || h<=0 || x+w>320 || y+h>240) return;
  for (int j=0;j<h;++j) memset(gfx_vram+(y+j)*320+x,index332(c),w);
}
#else
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, px);
}
void plat_fill(int x, int y, int w, int h, uint16_t c) {
  if (w > 0 && h > 0) eadk_display_push_rect_uniform((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, c);
}
#endif
bool plat_save(const char *name, const void *data, uint32_t len) { return ef_write(name, data, len); }
const uint8_t *plat_load(const char *name, uint32_t *len) { return ef_read(name, len); }
bool plat_remove(const char *name) { return ef_remove(name); }
void plat_begin(void) { np_app_begin();
#ifdef __TICE__
  ce_start();
#endif
}
int plat_end(void) {
#ifdef __TICE__
  gfx_End();
#endif
  return np_app_end();
}
bool plat_slow(void) { return epsilon_slow_model(); }
