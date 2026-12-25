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
# 16 rows of indexed pixels fit in the original RGB565 allocation with room for history.
s=s.replace('static uint8_t *band;', '''static uint8_t *band;
static Item history[150];
static char oldpool[GFX_TEXT_POOL];
static int oldcount=-1;
static const uint8_t *oldgrid;
''')
s=s.replace('it->seed = seed;', 'it->seed = shake ? seed : 0;')
s=s.replace('  for (int by0 = 0;', '''  const RoomInfo *current=world_room_info();
  const uint8_t *grid=current?current->grid:NULL;
  unsigned dirty=0;
  if(oldcount<0 || nitems>150 || grid!=oldgrid) dirty=0xffff;
  else {
    int count=nitems>oldcount?nitems:oldcount;
    for(int i=0;i<count;++i){
      const Item *a=i<nitems?items+i:NULL, *b=i<oldcount?history+i:NULL;
      if(a && b && !memcmp(a,b,sizeof(Item)) &&
          (a->kind!=I_TEXT || !memcmp(pool+a->ref,oldpool+a->ref,a->sub))) continue;
      int lo=a?a->y0:b->y0, hi=a?a->y1:b->y1;
      if(b && b->y0<lo) lo=b->y0;
      if(b && b->y1>hi) hi=b->y1;
      for(int j=lo/GFX_BAND;j*GFX_BAND<hi;++j)dirty|=1u<<j;
    }
  }
  if(!dirty) return;
  oldgrid=grid;
  oldcount=nitems>150?-1:nitems;
  if(oldcount>=0){
    if(nitems) memcpy(history,items,nitems*sizeof(Item));
    if(npool) memcpy(oldpool,pool,npool);
  }
  for (int by0 = 0;''')
s=s.replace('    int by1 = by0 + GFX_BAND;', '    if(!(dirty & (1u<<(by0/GFX_BAND)))) continue;\n    int by1 = by0 + GFX_BAND;')
s=s.replace('rast_sprite(const Item *it, int by0, int by1)', 'rast_sprite(const Item *it, int by0, int by1, bool first)')
s=s.replace('rast_sprite(it, by0, by1);','rast_sprite(it, by0, by1, i==0);')
s=s.replace('  int cx0 = it->x0, cx1 = it->x1;', '''  if(first && a<32) {
    for(int k=0;k<f.ncol;k++) pal[k]=blend(0,pal[k],a);
    a=32;
  }
  int cx0 = it->x0, cx1 = it->x1;''',1)
main=path.parent/'main.c'
main.write_text(main.read_text().replace('static uint16_t band[SCREEN_W * GFX_BAND];','static uint16_t band[SCREEN_W * GFX_BAND / 2];'))
# The final 15,360 bytes of the unused LCD page sit beyond the 60 KiB LZMA arena.
a=s.index('  for (int y = y0;',s.index('static void rast_tiles'))
b=s.index('/* a pseudo-random shake',a)
s=s[:a]+'''  static uint16_t tags[38];
  static uint8_t slots[256];
  static unsigned victim;
  int endy=uy1-it->y;
  if(y1>endy) y1=endy;
  if(y0<uy0-it->y) y0=uy0-it->y;
  if(y0<r->gy-it->y) y0=r->gy-it->y;
  if(rx0<r->gx-it->x) rx0=r->gx-it->x;
  for(int y=y0;y<y1;){
    int gy=y+it->y-r->gy, tr=gy/20, ty=gy%20;
    if(tr>=r->grows) break;
    int rows=20-ty;
    if(rows>y1-y) rows=y1-y;
    const uint8_t *ids=ut_row(r->grid,tr,2*r->gcols);
    int gx=rx0+it->x-r->gx, col=gx/20, tx=gx%20;
    for(int x=rx0;x<rx1 && col<r->gcols;col++){
      int n=20-tx;
      if(n>rx1-x) n=rx1-x;
      uint16_t id=rd16(ids+2*col);
      if(id!=0xffff){
        unsigned hash=(uint8_t)id;
        unsigned k=slots[hash];
        uint8_t *cache=(uint8_t*)lcd_Ram+76800UL+61440UL;
        if(!k || tags[k-1]!=id){
          k=victim+1;
          if(++victim==38) victim=0;
          slots[hash]=k; tags[k-1]=id;
          uint8_t *dst=cache+(k-1)*400;
          Tile t;
          tile_get(id,&t);
          if(!t.bpp) memset(dst,rgb332(rd16(t.pal)),400);
          else if(t.bpp==8){
            for(unsigned j=0;j<400;j++) dst[j]=rgb332(rd16(t.pal+2*t.bits[j]));
          }else{
            uint8_t pal[16];
            for(unsigned j=0;j<t.ncol && j<16;j++) pal[j]=rgb332(rd16(t.pal+2*j));
            unsigned mask=(1u<<t.bpp)-1;
            const uint8_t *q=t.bits;
            for(unsigned j=0;j<400;){
              unsigned bits=*q++;
              for(unsigned m=0;m<8;m+=t.bpp){
                dst[j++]=pal[bits&mask];bits>>=t.bpp;
              }
            }
          }
        }
        uint8_t *dst=band+(y-by0)*SCREEN_W+x;
        const uint8_t *src=cache+(k-1)*400+ty*20+tx;
        for(int j=0;j<rows;j++){
          memcpy(dst,src,n);
          dst+=SCREEN_W;src+=20;
        }
      }
      x+=n;tx=0;
    }
    y+=rows;
  }
}

''' +s[b:]
# Unpack monochrome sprites eight pixels at a time.
table=','.join(str(255*((v>>i)&1)) for v in range(256) for i in range(8))
s=s.replace('static void rast_sprite(', 'static const uint8_t mono[2048]={'+table+'};\nstatic void rast_sprite(')
s=s.replace('if (f.bpp==8) { for', '''if(f.ncol==1) {
          if(len==1) *out=pal[0]; else if(len) memset(out,pal[0],len);
        } else if(f.bpp==1 && !pal[0] && pal[1]==255){
          int left=len;
          const uint8_t *q=p;
          while(left>=8){ memcpy(out,mono+8u*(*q++),8);out+=8;left-=8; }
          if(left) memcpy(out,mono+8u*(*q),left);
        } else if (f.bpp==8) { for''')
# Match stable trailing commands even when the heart blinks or a bullet vanishes.
s=s.replace('    int count=nitems>oldcount?nitems:oldcount;', '''    int na=nitems, nb=oldcount;
    while(na && nb){
      const Item *v=items+na-1;
      if(memcmp(v,history+nb-1,sizeof(Item)) ||
         (v->kind==I_TEXT && memcmp(pool+v->ref,oldpool+v->ref,v->sub)))break;
      --na;--nb;
    }
    int count=na>nb?na:nb;''').replace('i<nitems?items+i:NULL, *b=i<oldcount?', 'i<na?items+i:NULL, *b=i<nb?')
# Reproduce the exact background spans in UTD1 sprite 18 without decoding
# the same run list for each band on every animation frame.
s=s.replace('  if (!frame_get(it->ref, it->sub, &f)) return;', '''  if(first && it->ref==SPR_BATTLEBG && !it->flags && !it->color && it->alpha==255 &&
      it->x0==0 && it->x1==320 && it->y0==0 && it->y1==240){
    uint8_t c=rgb332(0x2589);
    uint8_t *q=band;
    for(int y=by0;y<by1 && y<=122;y++,q+=320){
      if(y==4 || y==122) memset(q+8,c,304);
      else if(y==63) memset(q+7,c,305);
      else if(y>4) q[7]=q[57]=q[109]=q[158]=q[210]=q[261]=q[311]=c;
    }
    return;
  }
  if (!frame_get(it->ref, it->sub, &f)) return;''',1)
# Track top and bottom dirty scanlines for small sprite changes.
s=s.replace('  unsigned dirty=0;', '''  unsigned dirty=0;
  int top=SCREEN_H,bottom=0;''').replace('dirty=0xffff;', '{dirty=0xffff;top=0;bottom=SCREEN_H;}')
s=s.replace('      for(int j=lo/GFX_BAND;', '''      if(lo<top) top=lo;
      if(hi>bottom) bottom=hi;
      for(int j=lo/GFX_BAND;''')
s=s.replace('    int by1 = by0 + GFX_BAND;', '''    int start=by0>top?by0:top;
    int stop=by0+GFX_BAND<bottom?by0+GFX_BAND:bottom;
    int by1 = by0 + GFX_BAND;''')
s=s.replace('memcpy((uint8_t *)lcd_Ram + by0*SCREEN_W, band, SCREEN_W*GFX_BAND);','memcpy((uint8_t *)lcd_Ram + start*SCREEN_W, band+(start-by0)*SCREEN_W, SCREEN_W*(stop-start));')
# Limit compositing to damaged columns within each 16-line band.
s=s.replace('  unsigned dirty=0;', '''  unsigned dirty=0;
  int16_t left[16],right[16];
  for(int j=0;j<16;j++){left[j]=SCREEN_W;right[j]=0;}''')
s=s.replace('dirty=0xffff;top=0;bottom=SCREEN_H;', '''dirty=0xffff;top=0;bottom=SCREEN_H;
    for(int j=0;j<16;j++){left[j]=0;right[j]=SCREEN_W;}''')
s=s.replace('for(int j=lo/GFX_BAND;j*GFX_BAND<hi;++j)dirty|=1u<<j;', '''int l=a?a->x0:b->x0, r=a?a->x1:b->x1;
      if(b && b->x0<l)l=b->x0;
      if(b && b->x1>r)r=b->x1;
      for(int j=lo/GFX_BAND;j*GFX_BAND<hi;++j){
        dirty|=1u<<j;
        if(l<left[j])left[j]=l;
        if(r>right[j])right[j]=r;
      }''')
s=s.replace('    memset(band, 0, SCREEN_W * GFX_BAND);','''    int l=left[by0/GFX_BAND],r=right[by0/GFX_BAND];
    if(r-l>224){l=0;r=SCREEN_W;}
    if(r<=l)continue;
    if(r-l==SCREEN_W) memset(band,0,SCREEN_W*GFX_BAND);
    else for(int k=0;k<GFX_BAND;k++) memset(band+k*SCREEN_W+l,0,r-l);''')
s=s.replace('if (it->y1 <= by0 || it->y0 >= by1) continue;', 'if (it->y1 <= by0 || it->y0 >= by1 || it->x1<=l || it->x0>=r) continue;')
s=s.replace('case I_TILES: rast_tiles(it, by0, by1); break;', '''case I_TILES: {
          Item clip=*it;
          if(clip.x0<l)clip.x0=l;
          if(clip.x1>r)clip.x1=r;
          rast_tiles(&clip,by0,by1);
          break;
        }''')
s=s.replace('    memcpy((uint8_t *)lcd_Ram + start*SCREEN_W,', '''    if(r-l!=SCREEN_W){
      for(int y=start;y<stop;y++)
        memcpy((uint8_t*)lcd_Ram+y*SCREEN_W+l,band+(y-by0)*SCREEN_W+l,r-l);
    }else memcpy((uint8_t *)lcd_Ram + start*SCREEN_W,''')
assert 'right[j]=r' in s and 'if(r-l!=SCREEN_W)' in s
# When the entire tile plane pans, reuse the previous LCD image.
# Refresh exposed strips and every foreground object's old and new coverage.
s=s.replace('  unsigned dirty=0;', '''  int dx=0,dy=0;
  if(grid && grid==oldgrid && nitems>0 && nitems<=150 && oldcount>0 &&
     items[0].kind==I_TILES && history[0].kind==I_TILES &&
     !items[0].x0 && !items[0].y0 && items[0].x1==320 && items[0].y1==240 &&
     !history[0].x0 && !history[0].y0 && history[0].x1==320 && history[0].y1==240){
    dx=items[0].x-history[0].x;dy=items[0].y-history[0].y;
    if(dx<-12||dx>12||dy<-12||dy>12) dx=dy=0;
  }
  unsigned dirty=0;''')
s=s.replace('    int na=nitems, nb=oldcount;', '''    if(dx||dy){
      int delta=dy*320+dx;
      uint8_t *lcd=(uint8_t*)lcd_Ram;
      if(delta>0)memmove(lcd,lcd+delta,76800UL-delta);
      else memmove(lcd-delta,lcd,76800UL+delta);
      if(dx){
        Item strip=items[0];
        strip.x0=dx>0?320-dx:0;strip.x1=dx>0?320:-dx;
        uint8_t *saved=band;
        band=lcd;
        for(int y=0;y<240;y++)memset(lcd+y*320+strip.x0,0,strip.x1-strip.x0);
        rast_tiles(&strip,0,240);
        band=saved;
      }
      for(int pass=0;pass<3;pass++){
        int count=pass==0?oldcount:pass==1?nitems:(dy!=0);
        for(int i=pass==2?0:1;i<count;i++){
          const Item *it=pass==0?history+i:items+i;
          int l=it->x0,r=it->x1,lo=it->y0,hi=it->y1;
          if(!pass){l-=dx;r-=dx;lo-=dy;hi-=dy;}
          if(pass==2){lo=dy>0?240-dy:0;hi=dy>0?240:-dy;}
          if(l<0)l=0;
          if(r>320)r=320;
          if(lo<0)lo=0;
          if(hi>240)hi=240;
          if(l>=r||lo>=hi)continue;
          if(lo<top)top=lo;
          if(hi>bottom)bottom=hi;
          for(int j=lo/GFX_BAND;j*GFX_BAND<hi;j++){
            dirty|=1u<<j;
            if(l<left[j])left[j]=l;
            if(r>right[j])right[j]=r;
          }
        }
      }
    }
    int na=(dx||dy)?0:nitems, nb=(dx||dy)?0:oldcount;''')
s=s.replace('if(!dirty) return;', 'if(!dirty && !dx && !dy) return;')
assert 'int delta=dy*320+dx' in s
path.write_text(s)

# Use direct formation coordinates. A biased table reference can point
# outside its section after the linker separates archive pages.
mon=path.parent/'monsters.c'
m=mon.read_text()
a=m.index('  static const int16_t xs[3][3]')
b=m.index('  b->nmon',a)
m=m[:a]+m[b:]
m=m.replace('xs[f->n - 1][i]', '(f->n==1 ? 160 : f->n==2 ? 108+104*i : 70+90*i)')
mon.write_text(m)
# Formatting calls load the entire printf overlay. Keep the last values.
battle=path.parent/'battle.c'
m=battle.read_text().replace('void battle_draw_hud(void) {\n  char s[40];','''void battle_draw_hud(void) {
  static char lv[40], hp[40];
  static int lastlv=-1, lasthp=-1, lastmax=-1;''')
m=m.replace('snprintf(s, sizeof s, "LV %d", sv.lv);','if(lastlv!=sv.lv){snprintf(lv,sizeof lv,"LV %d",sv.lv);lastlv=sv.lv;}').replace('66, 201, s,','66, 201, lv,')
m=m.replace('snprintf(s, sizeof s, "%d / %d", max_i(0, sv.hp), sv.maxhp);','if(lasthp!=sv.hp || lastmax!=sv.maxhp){snprintf(hp,sizeof hp,"%d / %d",max_i(0,sv.hp),sv.maxhp);lasthp=sv.hp;lastmax=sv.maxhp;}').replace('137 + w + 8, 201, s,','137 + w + 8, 201, hp,')
battle.write_text(m)

# Track the used prefix of the projectile pool. Do not limit allocation.
bul=path.parent/'bullets.c'
q=bul.read_text().replace('Bullet bullets[MAX_BULLETS];','Bullet bullets[MAX_BULLETS];\nint ut_bullet_end;')
q=q.replace('void bullets_clear(void) {','void bullets_clear(void) { ut_bullet_end=0;')
q=q.replace('      memset(b, 0, sizeof *b);','      if(i>=ut_bullet_end) ut_bullet_end=i+1;\n      memset(b, 0, sizeof *b);',1)
q=q.replace('i < MAX_BULLETS; i++) {','i < ut_bullet_end; i++) {')
bul.write_text(q)
q=mon.read_text().replace('i < MAX_BULLETS; i++) {','i < ut_bullet_end; i++) {')
mon.write_text('extern int ut_bullet_end;\n'+q)

# Only modify the temporary CE checkout. Replace LZMA assets with independently
# decodable LZ4 blocks. Keep the existing block IDs, row tables and cache.
root=path.parent
tools=Path(__file__).parent
packer=tools/'ut_pack.py'
helper="""def quick_blocks(d):
    import ctypes as ct, lzma, struct
    lib=ct.CDLL('liblz4.so.1')
    hc=lib.LZ4_compress_HC
    hc.argtypes=[ct.c_char_p,ct.c_void_p,ct.c_int,ct.c_int,ct.c_int]
    check=lib.LZ4_decompress_safe
    check.argtypes=[ct.c_char_p,ct.c_void_p,ct.c_int,ct.c_int]
    b,v=struct.unpack_from('<II',d,44)
    count=unpack_from('<I',d,b)[0]
    assert d[b+4]==0
    result=bytearray(d[:b+12+8*count])
    result[b+4:b+8]=b'LZ4C'
    for i in range(count):
        field=b+12+8*i
        off,size=unpack_from('<II',d,field)
        end=b+unpack_from('<I',d,field+8)[0] if i+1<count else v
        assert 0<size<=61440
        dec=lzma.LZMADecompressor(format=lzma.FORMAT_RAW,filters=[dict(id=lzma.FILTER_LZMA1,dict_size=65536,lc=0,lp=0,pb=0)])
        raw=dec.decompress(d[b+off:end],max_length=size)
        assert len(raw)==size
        encoded=ct.create_string_buffer(size+512)
        n=hc(raw,encoded,size,len(encoded),12)
        assert 0<n<=60000
        blob=encoded.raw[:n]
        test=ct.create_string_buffer(size)
        assert check(blob,test,n,size)==size and test.raw==raw
        pack_into('<I',result,field,len(result)-b)
        result.extend(blob)
    pack_into('<I',result,48,len(result))
    result.extend(d[v:])
    print('Verified LZ4 roundtrip',count,'blocks. Extra archive bytes:',len(result)-len(d))
    return bytes(result)

"""
packer.write_text(packer.read_text().replace('def build(src,out):',helper+'def build(src,out):').replace('d=compact(d)','d=quick_blocks(compact(d))'))
decode="""static bool expand_fast(uint8_t *out,unsigned size,const uint8_t *p,unsigned bytes) {
  if(!p)return false;
  const uint8_t *end=p+bytes;
  uint8_t *start=out,*stop=out+size;
  while(p<end){
    unsigned token=*p++,lit=token>>4,match=4+(token&15);
    if(lit==15){
      unsigned a;
      do {if(p>=end)return false;a=*p++;lit+=a;}while(a==255);
    }
    if(lit>(unsigned)(end-p)||lit>(unsigned)(stop-out))return false;
    if(lit){memcpy(out,p,lit);out+=lit;p+=lit;}
    if(p==end)return out==stop;
    if(end-p<2)return false;
    unsigned back=p[0]+256u*p[1];p+=2;
    if(!back||back>(unsigned)(out-start))return false;
    if(match==19){
      unsigned a;
      do {if(p>=end)return false;a=*p++;match+=a;}while(a==255);
    }
    if(match>(unsigned)(stop-out))return false;
    if(back==1)memset(out,out[-1],match);
    else if(back>=match)memcpy(out,out-back,match);
    else {
      uint8_t *q=out;
      unsigned left=match;
      while(left){
        unsigned n=left<back?left:back;
        memcpy(q,q-back,n);q+=n;left-=n;back+=n;
      }
    }
    out+=match;
  }
  return false;
}

"""
blk=root/'blk.c'
v=blk.read_text()
v=v[:v.index('/* the decoder')] + decode + v[v.index('static void init('):]
v=v[:v.index('  SizeT out')] + '''  if(!expand_fast(arena+b->off,size,record_at(SEC_BLOCKS,off),next-off)){
''' + v[v.index('    drop(k);',v.index('  SizeT out')):]
blk.write_text(v)
res=root/'res.c'
res.write_text(res.read_text().replace('rd32(ut_bin+4)==11;', 'rd32(ut_bin+4)==11 && !memcmp(section(SEC_BLOCKS)+4,"LZ4C",4);'))

# Instant pages. Preserve expression marks, choice handling, and automatic
# continuation. Hold timed lines briefly unless the player advances.
txt=root/'text.c'
v=txt.read_text()
a=v.index('  if (!w->done) {',v.index('bool writer_update'))
b=v.index('  if (w->choices)',a)
v=v[:a]+'''  if (!w->done) {
    show_all(w);
    w->pause = w->auto_close ? 18 : 0;
    return true;
  }
  if (w->pause && !(pressed & (K_Z|K_X))) { w->pause--; return true; }
''' +v[b:]
v=v.replace('int fr = writer_talking(&box) ? (box.shown / 2) & 1 : 0;', 'int fr = 0;')
txt.write_text(v)
world=root/'world.c'
v=world.read_text().replace('#define FADE_FRAMES 4','#define FADE_FRAMES 1').replace('fade.hold = hold;', 'fade.hold = hold>0 ? 1 : 0;')
world.write_text(v)
game=root/'game.c'
v=game.read_text().replace('      world_draw();','      if(g_fade==255) break;\n      world_draw();')
game.write_text(v)
menu=root/'menu.c'
v=menu.read_text().replace('st = S_GAMEOVER, t = 0;', 'st = S_GAMEOVER, t = 45;')
v=v.replace('gfx_sprite(SPR_GAMEOVERBG, 0, 0, 0, 0, (uint8_t)min_i(255, t * 6));','gfx_text(FONT_MAIN, 115, 75, "GAME OVER", C_WHITE, 255);')
menu.write_text(v)
v=battle.read_text().replace('bt.phase = P_DEATH, bt.t = 0;', 'battle_end(BR_DIED);')
v=v.replace('if (bt.t >= 70) battle_end(BR_DIED);','battle_end(BR_DIED);')
a=v.index('  if (bt.phase == P_DEATH) {')
b=v.index('  if (bt.scripted)',a)
v=v[:a]+v[b:]
battle.write_text(v)

# Skip incidental animation without advancing scripted characters or events.
v=battle.read_text().replace('m->gone = true, m->dust = 1;', 'm->gone = true, m->dust = 0;')
v=v.replace('bt.phase = P_STRIKE;\n  bt.t = 0;', 'bt.phase = P_STRIKE;\n  bt.t = 17;')
v=v.replace('if (bt.t >= 60) {','if (bt.t >= 30) {').replace('if (bt.t >= 40) battle_end(BR_FLED);','if (bt.t >= 4) battle_end(BR_FLED);')
a=v.index('  if (bt.phase == P_STRIKE && bt.t < 18')
b=v.index('  draw_damage();',a)
battle.write_text(v[:a]+v[b:])
# Leave setup calls that clear state across areas intact.
rooms=root/'rooms.c'
v=rooms.read_text()
for name,low,high in [('wf2','WF_DUMP','WF_TEMMIE'),('ht2','HT_HOTDOG','HT_COREVIEW2'),
                      ('ht3','HT_L3','HT_CROSS3'),('res','RES_OUTSIDE','RES_ROOM'),
                      ('core','CORE_APPROACH','CORE_HALL'),('nh','NH_TOWN','NH_WALL')]:
    call=name+'_setup(room, from);'
    v=v.replace('  '+call,f'  if(room>=ROOM_{low} && room<=ROOM_{high}) '+call)
rooms.write_text(v)

# The one-switch caves start just 30 pixels above the landing point.
# Avoid spawning outside their collision grids and searching for a floor.
pit=root/'ruins2.c'
v=pit.read_text()
a=v.index('  pl.hidden = true;',v.index('static int ev_fall(Ev *c) {'))
b=v.index('  EV_END;',a)
v=v[:a]+'''  if (g_room == ROOM_RUINS16) {
    FADE_TO(c->v[0], c->v[1], c->v[2], DIR_DOWN);
    pl.hidden = false;
  } else {
'''+v[a:b]+'''  }
'''+v[b:]
pit.write_text(v)

# Read bounds only when crossing a room edge. A full room_info call also
# resolves multiple archive pointers that the bounds test doesn't need.
v=world.read_text()
a=v.index('  for (int r = 0; r < NUM_ROOMS;',v.index('static int room_at('))
b=v.index('  return -1;',a)
v=v[:a]+'''  const uint8_t *p = section(SEC_ROOMS)+4;
  for (int r=0;r<NUM_ROOMS;r++,p+=32) {
    if(p[28]!=room.area) continue;
    int dx=x-rds16(p),dy=y-rds16(p+2);
    if(dx>=0 && dy>=0 && dx<rds16(p+4) && dy<rds16(p+6)) return r;
  }
'''+v[b:]
world.write_text(v)
