"""Generate an 8-bit renderer in the temporary CE build only."""
from pathlib import Path
path=Path('games/undertale/src/gfx.c')
s=path.read_text()
s=s.replace('static uint16_t *band;', 'static uint8_t *band;').replace('band = px;', 'band = (uint8_t *)px;')
s=s.replace('uint16_t *row = band','uint8_t *row = band')
s=s.replace('sizeof(uint16_t) * SCREEN_W * GFX_BAND','SCREEN_W * GFX_BAND')
s=s.replace('plat_push(0, by0, SCREEN_W, GFX_BAND, band);','memcpy((uint8_t *)lcd_Ram + by0*SCREEN_W, band, SCREEN_W*GFX_BAND);')
a=s.index('static inline uint16_t blend')
b=s.index('static void rast_rect',a)
s=s[:a]+'''#include <sys/lcd.h>
static inline uint8_t rgb332(uint16_t c) {
  return ((c>>8)&224) | ((c>>6)&28) | ((c>>3)&3);
}
static inline unsigned a32(uint8_t a) { return (a*32u+127)/255; }
static inline uint8_t blend(uint8_t d,uint8_t s,unsigned a) {
  if (d==s || !a) return d;
  unsigned back=32-a;
  return ((((d&224)*back+(s&224)*a)>>5)&224) |
         ((((d&28)*back+(s&28)*a)>>5)&28) |
         (((d&3)*back+(s&3)*a)>>5);
}
''' + s[b:]
s=s.replace('uint32_t a = a32','unsigned a = a32').replace('it->color = color;', 'it->color = rgb332(color);').replace('it->color = color,','it->color = rgb332(color),')
s=s.replace('static Item items','static inline uint8_t rgb332(uint16_t c);\nstatic Item items')
s=s.replace('uint16_t pal[','uint8_t pal[').replace('pal[k] = it->color ? it->extra : rd16(f.pal + 2 * k);','pal[k] = rgb332(it->color ? it->extra : rd16(f.pal + 2 * k));')
s=s.replace('uint16_t c = pal[','uint8_t c = pal[').replace('uint16_t col = pal[','uint8_t col = pal[')
s=s.replace('uint16_t c = rd16(t.pal);','uint8_t c = rgb332(rd16(t.pal));').replace('pal[k] = rd16(t.pal + 2 * k);','pal[k] = rgb332(rd16(t.pal + 2 * k));').replace('= rd16(t.pal + 2 * t.bits[base + k]);','= rgb332(rd16(t.pal + 2 * t.bits[base + k]));')
s=s.replace('for (int k = 0; k < n; k++) row[x + k] = c;', 'memset(row+x,c,n);').replace('for (int x = it->x0; x < it->x1; x++) row[x] = it->color;', 'memset(row+it->x0,it->color,it->x1-it->x0);')
s=s.replace('for (int k = 0; k < len; k++) {\n        int sx', '''if (!fx && a>=32 && it->x+x>=cx0 && it->x+x+len<=cx1) {
        uint8_t *out=row+it->x+x;
        if (f.bpp==8) { for(int j=0;j<len;j++) *out++=pal[p[j]]; }
        else if (!f.bpp) memset(out,pal[0],len);
        else {
          unsigned mask=(1u<<f.bpp)-1, bits=0, v=0;
          const uint8_t *q=p;
          for (int j=0;j<len;j++) {
            if (!bits) {v=*q++;bits=8;}
            *out++=pal[v&mask];v>>=f.bpp;bits-=f.bpp;
          }
        }
      } else for (int k = 0; k < len; k++) {
        int sx''')
path.write_text(s)
