/* The player: Minecraft 1.8's movement (EntityLivingBase.moveEntityWithHeading: 0.1 a tick on the ground, slowed
 * by friction 0.546, 0.02 in the air, gravity 0.08 and drag 0.98, a jump of 0.42, swimming), the box of 0.6 x
 * 1.8 against the blocks, mining (Block.getPlayerRelativeBlockHardness: the tool's speed over the hardness, 30
 * ticks for each with the right tool, 100 without), placing, falling, drowning, lava, and health coming back.
 * Fixed point: 4096 a block. */
#include "nb.h"
#include "draw.h"

Player pl;

#define W2 (FX1 * 3 / 10)    /* half the box's width */
#define BOX_H (FX1 * 18 / 10)
#define C(v) ((fx)((v) * 4096 + ((v) >= 0 ? 0.5 : -0.5)))

static bool solid_at(int x, int y, int z) { return (blk_flags[world_get(x, y, z)] & BF_SOLID) != 0; }

/* the box: feet at (x, y, z); how far it can move d along axis a (0 x, 1 y, 2 z) before a solid block */
static fx clip_move(fx x, fx y, fx z, int a, fx d) {
  if (!d) return 0;
  fx lo[3] = {x - W2, y, z - W2}, hi[3] = {x + W2, y + BOX_H, z + W2};
  /* the blocks the box overlaps across the other two axes (touching is not overlapping) */
  int b0[3], b1[3];
  for (int k = 0; k < 3; k++) b0[k] = FXI(lo[k]), b1[k] = FXI(hi[k] - 1);
  if (d > 0) {
    int s = FXI(hi[a] - 1) + 1, e = FXI(hi[a] + d - 1);
    for (int c = s; c <= e; c++) {
      b0[a] = b1[a] = c;
      for (int i = b0[0]; i <= b1[0]; i++)
        for (int j = b0[1]; j <= b1[1]; j++)
          for (int k = b0[2]; k <= b1[2]; k++)
            if (solid_at(i, j, k)) return (fx)c * FX1 - hi[a];
    }
  } else {
    int s = FXI(lo[a]) - 1, e = FXI(lo[a] + d);
    for (int c = s; c >= e; c--) {
      b0[a] = b1[a] = c;
      for (int i = b0[0]; i <= b1[0]; i++)
        for (int j = b0[1]; j <= b1[1]; j++)
          for (int k = b0[2]; k <= b1[2]; k++)
            if (solid_at(i, j, k)) return (fx)(c + 1) * FX1 - lo[a];
    }
  }
  return d;
}

/* standing on something, a little lower? (sneaking keeps the player from walking off an edge) */
static bool ground_under(fx x, fx y, fx z) { return clip_move(x, y, z, 1, -C(0.6)) != -C(0.6); }

static void move(fx dx, fx dy, fx dz) {
  fx ody = dy, odx = dx, odz = dz;
  if (pl.sneaking && pl.on_ground && !pl.flying) {
    /* (Entity.moveEntity: back off while the step would leave no ground) */
    while (dx && !ground_under(pl.x + dx, pl.y, pl.z)) dx = dx > C(0.05) ? dx - C(0.05) : dx < -C(0.05) ? dx + C(0.05) : 0;
    while (dz && !ground_under(pl.x, pl.y, pl.z + dz)) dz = dz > C(0.05) ? dz - C(0.05) : dz < -C(0.05) ? dz + C(0.05) : 0;
    odx = dx, odz = dz;
  }
  dy = clip_move(pl.x, pl.y, pl.z, 1, dy);
  pl.y += dy;
  dx = clip_move(pl.x, pl.y, pl.z, 0, dx);
  pl.x += dx;
  dz = clip_move(pl.x, pl.y, pl.z, 2, dz);
  pl.z += dz;
  pl.on_ground = ody < 0 && dy != ody;
  if (dy != ody) pl.vy = 0;
  if (dx != odx) pl.vx = 0;
  if (dz != odz) pl.vz = 0;
}

/* Entity.moveFlying: speed f along the input, turned by the yaw */
static void move_flying(int s, int fw, fx f) {
  /* inputs: -98..98 (Minecraft's 0.98); their length, at least 1, spreads the speed over both */
  int32_t d2 = (int32_t)s * s + (int32_t)fw * fw;
  if (!d2) return;
  int d = 100;
  while ((int32_t)(d + 1) * (d + 1) <= d2) d++;
  fx ks = f * s / d, kf = f * fw / d;
  int sy = fsin(pl.yaw), cy = fcos(pl.yaw);
  pl.vx += (ks * cy - kf * sy) >> 14;
  pl.vz += (kf * cy + ks * sy) >> 14;
}

static bool in_block(int b) {
  /* any cell the box (a little smaller) is in holds b */
  fx m = C(0.001);
  for (int i = FXI(pl.x - W2 + m); i <= FXI(pl.x + W2 - m); i++)
    for (int j = FXI(pl.y + C(0.4)); j <= FXI(pl.y + BOX_H - C(0.4)); j++)
      for (int k = FXI(pl.z - W2 + m); k <= FXI(pl.z + W2 - m); k++)
        if (world_get(i, j, k) == b) return true;
  return false;
}

void player_hurt(int halves) {
  if (pl.mode || pl.dead || pl.hurt_time > 0 || halves <= 0) return;
  pl.health -= halves;
  pl.hurt_time = 10;
  if (pl.health <= 0) pl.health = 0, pl.dead = true, gui_open(GUI_DEATH);
}

/* ---------------------------------------------------------------- the block looked at */
int ray_pick(int reach, int *hx, int *hy, int *hz, int *face) {
  /* from the eyes along the view: a cell at a time (voxel traversal) */
  int sy = fsin(pl.yaw), cy = fcos(pl.yaw), sp = fsin((uint16_t)pl.pitch), cp = fcos((uint16_t)pl.pitch);
  int32_t d[3] = {-(int32_t)sy * cp >> 14, -sp, (int32_t)cy * cp >> 14};   /* Q14 */
  fx o[3] = {pl.x, pl.y + (pl.sneaking ? C(1.54) : C(1.62)), pl.z};
  int c[3], step[3];
  int32_t tmax[3], tdel[3];   /* in 1/4096 blocks of the ray */
  for (int k = 0; k < 3; k++) {
    c[k] = FXI(o[k]);
    int32_t frac = o[k] - (fx)c[k] * FX1;
    if (d[k] > 0) step[k] = 1, tdel[k] = (int32_t)(((int32_t)FX1 << 14) / d[k]), tmax[k] = (int32_t)(((int32_t)(FX1 - frac) << 14) / d[k]);
    else if (d[k] < 0) step[k] = -1, tdel[k] = (int32_t)(((int32_t)FX1 << 14) / -d[k]), tmax[k] = (int32_t)(((int32_t)frac << 14) / -d[k]);
    else step[k] = 0, tdel[k] = tmax[k] = 0x7FFFFFFF;
  }
  int f = -1;
  for (int n = 0; n < 32; n++) {
    int b = world_get(c[0], c[1], c[2]);
    if (b != B_AIR && !(blk_flags[b] & BF_LIQUID) && n > 0) {
      *hx = c[0], *hy = c[1], *hz = c[2], *face = f;
      return b;
    }
    if (n == 0 && b != B_AIR && !(blk_flags[b] & BF_LIQUID)) {
      *hx = c[0], *hy = c[1], *hz = c[2], *face = 1;
      return b;
    }
    int k = tmax[0] < tmax[1] ? (tmax[0] < tmax[2] ? 0 : 2) : (tmax[1] < tmax[2] ? 1 : 2);
    if (tmax[k] > reach) break;
    c[k] += step[k];
    tmax[k] += tdel[k];
    /* the face entered: -Y +Y -Z +Z -X +X (index of the face of the new cell towards where the ray came from) */
    f = k == 1 ? (step[k] > 0 ? 0 : 1) : k == 2 ? (step[k] > 0 ? 2 : 3) : (step[k] > 0 ? 4 : 5);
  }
  return 0;
}

/* ---------------------------------------------------------------- items */
int item_max(int id) { return id == I_GLIDER || (id >= IT0 && (it_kind[id - IT0] & 15)) ? 1 : 64; }
int item_dur(int id) { return id >= IT0 ? it_dur[id - IT0] : 0; }

int inv_add(int id, int n, int dmg) {
  int mx = item_max(id);
  for (int pass = 0; pass < 2 && n > 0; pass++)
    for (int i = 0; i < 36 && n > 0; i++) {
      Stack *s = &pl.inv[i];
      if (pass == 0 && s->id == id && s->n < mx && mx > 1) {
        int k = mx - s->n < n ? mx - s->n : n;
        s->n = (uint8_t)(s->n + k), n -= k;
      } else if (pass == 1 && !s->id) {
        int k = n < mx ? n : mx;
        s->id = (uint8_t)id, s->n = (uint8_t)k, s->dmg = (uint16_t)dmg, n -= k;
      }
    }
  return n;
}

/* the ticks it takes to mine b with what is held (ForgeHooks-free 1.8: getPlayerRelativeBlockHardness) */
static bool can_harvest(int b, int tool, int tier) {
  /* (every block mined fastest with a pickaxe here is rock or metal: it needs one) */
  if ((blk_tool[b] & 15) != T_PICKAXE) return true;
  return tool == T_PICKAXE && tier >= blk_tool[b] >> 4;
}
static int break_time(int b) {
  int hard = blk_hard[b];   /* x 4 */
  if (hard == 255) return -1;
  if (pl.mode) return 0;
  if (hard == 0) return 0;
  const Stack *h = held();
  int tool = 0, tier = 0, speed = 1;
  if (h->id >= IT0) {
    int k = it_kind[h->id - IT0];
    tool = k & 15, tier = k >> 4;
    if (tool && tool == (blk_tool[b] & 15)) speed = it_speed[h->id - IT0];
    if (tool == T_SWORD && (b == B_LEAVES_OAK || b == B_LEAVES_SPRUCE || b == B_LEAVES_BIRCH)) speed = 1;
  }
  int per = can_harvest(b, tool, tier) ? 30 : 100;
  /* ticks = hardness * per / speed, a little more under water or in the air */
  int32_t t = ((int32_t)hard * per + speed * 4 - 1) / (speed * 4);
  if (pl.in_water) t *= 5;
  if (!pl.on_ground && !pl.flying) t *= 5;
  return (int)(t < 1 ? 1 : t);
}

static void wear(void) {
  Stack *h = held();
  if (pl.mode || h->id < IT0 || !(it_kind[h->id - IT0] & 15)) return;
  if (++h->dmg >= it_dur[h->id - IT0]) h->id = 0, h->n = 0, h->dmg = 0;
}

static void break_block(int x, int y, int z) {
  if (!in_win(x, y, z)) return;
  if (!world_can_edit(x, y, z)) { gui_message("World edit limit reached"); return; }
  int b = world_get(x, y, z);
  if (b == B_CHEST || b == B_FURNACE || b == B_FURNACE_LIT) {
    Tile *t = tile_at(x, y, z);
    if (t && !pl.mode)
      for (int i = 0; i < 27; i++)
        if (t->s[i].id) inv_add(t->s[i].id, t->s[i].n, t->s[i].dmg);
    tile_remove(x, y, z);
  }
  world_set(x, y, z, B_AIR);
  if (!pl.mode) {
    const Stack *h = held();
    int tool = 0, tier = 0;
    if (h->id >= IT0) tool = it_kind[h->id - IT0] & 15, tier = it_kind[h->id - IT0] >> 4;
    int d = blk_drop[b];
    if (realm_at(x)==1 && b==B_GOLD_ORE) d=I_ALLOY;
    if (b == B_GRAVEL && rnd(10) == 0) d = I_FLINT;
    if (b == B_LEAVES_OAK && rnd(5) == 0) d = I_APPLE;
    if ((b == B_LEAVES_OAK || b == B_LEAVES_BIRCH || b == B_LEAVES_SPRUCE) && d == 255 && rnd(4) == 0)
      d = b == B_LEAVES_OAK ? B_SAPLING_OAK : b == B_LEAVES_BIRCH ? B_SAPLING_BIRCH : B_SAPLING_SPRUCE;
    if (d != 255 && can_harvest(b, tool, tier)) {
      int n = b == B_LAPIS_ORE ? 4 + rnd(5) : b == B_REDSTONE_ORE ? 4 + rnd(2) : 1;
      inv_add(d, n, 0);
      if (b == B_COAL_ORE || b == B_LAPIS_ORE || b == B_REDSTONE_ORE || b == B_DIAMOND_ORE) xp_add(1);
    }
    wear();
  }
  /* what stood on it falls (plants, torches); sand and gravel fall too */
  int above = world_get(x, y + 1, z);
  if (blk_model[above] == M_CROSS || blk_model[above] == M_TORCH) break_block(x, y + 1, z);
  for (int k = y + 1; k < WORLD_H; k++) {
    int a = world_get(x, k, z);
    if (a != B_SAND && a != B_GRAVEL) break;
    /* Both changes must fit; otherwise leave the falling block intact. */
    if (!world_can_edit(x, k, z) || !world_can_edit(x, k - 1, z)) break;
    world_set(x, k, z, B_AIR);
    world_set(x, k - 1, z, a);
  }
}

static void place(int x, int y, int z, int face) {
  Stack *h = held();
  if (!h->id || h->id >= IT0) return;
  int b = h->id;
  int nx = x + (face == 4 ? -1 : face == 5 ? 1 : 0), ny = y + (face == 0 ? -1 : face == 1 ? 1 : 0),
      nz = z + (face == 2 ? -1 : face == 3 ? 1 : 0);
  int there = world_get(nx, ny, nz);
  int at = world_get(x, y, z);
  if (at == B_TALL_GRASS || at == B_DEAD_BUSH) nx = x, ny = y, nz = z, there = at;
  else if (there != B_AIR && !(blk_flags[there] & BF_LIQUID)) return;
  if (!in_win(nx, ny, nz) || ny >= WORLD_H || ny < 1) return;
  /* plants need ground; torches a floor or a wall */
  int below = world_get(nx, ny - 1, nz);
  if (blk_model[b] == M_CROSS) {
    bool sap = b == B_SAPLING_OAK || b == B_SAPLING_SPRUCE || b == B_SAPLING_BIRCH || b == B_DANDELION || b == B_POPPY ||
               b == B_TALL_GRASS;
    if (sap && below != B_GRASS && below != B_DIRT && below != B_GRASS_SNOWED) return;
    if (b == B_DEAD_BUSH && below != B_SAND) return;
    if (b == B_SUGAR_CANE && below != B_SUGAR_CANE && below != B_GRASS && below != B_DIRT && below != B_SAND) return;
  }
  if (b == B_TORCH && !(blk_flags[below] & BF_OPAQUE) && face < 2) return;
  if (b == B_CACTUS && below != B_SAND && below != B_CACTUS) return;
  /* not into the player */
  if (blk_flags[b] & BF_SOLID) {
    fx x0 = pl.x - W2, x1 = pl.x + W2, z0 = pl.z - W2, z1 = pl.z + W2, y0 = pl.y, y1 = pl.y + BOX_H;
    if ((fx)nx * FX1 < x1 && (fx)(nx + 1) * FX1 > x0 && (fx)ny * FX1 < y1 && (fx)(ny + 1) * FX1 > y0 &&
        (fx)nz * FX1 < z1 && (fx)(nz + 1) * FX1 > z0)
      return;
  }
  if (!world_can_edit(nx, ny, nz)) {
    gui_message("World edit limit reached");
    return;
  }
  if (b == B_CHEST || b == B_FURNACE) {
    /* its front towards the player (BlockFurnace.onBlockPlacedBy) */
    int q = ((pl.yaw + 8192) >> 14) & 3;   /* 0 south, 1 west, 2 north, 3 east: the way the player faces */
    static const uint8_t front[4] = {2, 5, 3, 4};
    if (!tile_new(nx, ny, nz, b, front[q])) {
      gui_message("Too many chests and furnaces");
      return;
    }
  }
  world_set(nx, ny, nz, b);
  pl.swing = 6;
  if (!pl.mode && !--h->n) h->id = 0;
}

/* Three compact creatures, no per-cell entity or pathfinding allocation. */
enum { M_GRAZER=1,M_WANDERER,M_EMBER,M_WYRM };
typedef struct { int16_t x,z; uint8_t y,hp,kind; } Mob;
static Mob mob[3];
bool mobs_dirty;
void mobs_reset(void) { memset(mob,0,sizeof mob); mobs_dirty=true; }
static int abs_i(int a){return a<0?-a:a;}
static bool mob_floor(int x,int y,int z){
  if(!in_win(x,y,z)||!in_win(x,y+1,z)||!in_win(x,y-1,z))return false;
  return world_get(x,y,z)==B_AIR && world_get(x,y+1,z)==B_AIR &&
    (blk_flags[world_get(x,y-1,z)] & BF_SOLID);
}
static bool mob_visible(const Mob*m){
  /* Centre-point occlusion with half-block sampling; no render depth map. */
  fx dx=(fx)m->x*FX1+FX1/2-pl.x, dz=(fx)m->z*FX1+FX1/2-pl.z;
  fx dy=(fx)m->y*FX1+FX1-pl.y-FX1*162/100;
  int n=2*(abs_i(FXI(dx))+abs_i(FXI(dz))+abs_i(FXI(dy)))+2;
  if(n>38)return false;
  fx sx=dx/n,sy=dy/n,sz=dz/n, x=pl.x,y=pl.y+FX1*162/100,z=pl.z;
  for(int i=1;i<n;i++){
    x+=sx;y+=sy;z+=sz;
    if(blk_flags[world_get(FXI(x),FXI(y),FXI(z))]&BF_SOLID)return false;
  }
  return true;
}
static bool mob_project(const Mob*m,int*cx,int*cy,int*w,int*h){
  int dx=(int)(((fx)m->x*FX1+FX1/2-pl.x)>>4);
  int dz=(int)(((fx)m->z*FX1+FX1/2-pl.z)>>4);
  int dy=(int)(((fx)m->y*FX1+FX1-pl.y-FX1*162/100)>>4);
  if(abs_i(dx)>view_dist*256||abs_i(dz)>view_dist*256||abs_i(dy)>view_dist*256)return false;
  int s=fsin(pl.yaw),c=fcos(pl.yaw),sp=fsin((uint16_t)pl.pitch),cp=fcos((uint16_t)pl.pitch);
  int ahead=(int)((-(int32_t)dx*s+(int32_t)dz*c)>>14);
  int side=(int)((-(int32_t)dx*c-(int32_t)dz*s)>>14);
  int dep=(int)(((int32_t)ahead*cp-(int32_t)dy*sp)>>14);
  int up=(int)(((int32_t)ahead*sp+(int32_t)dy*cp)>>14);
  if(dep<128 || dep>view_dist*256)return false;
  *cx=160+(int)((int32_t)side*171/dep);*cy=120-(int)((int32_t)up*171/dep);
  *h=(m->kind==M_GRAZER?220:m->kind==M_WYRM?500:360)*171L/dep;
  if(*h>86)*h=86;if(*h<5)*h=5;
  *w=m->kind==M_WYRM?*h*2:m->kind==M_GRAZER?*h*3/2:*h/2;
  return *cx+*w/2>0&&*cx-*w/2<320&&*cy+*h/2>0&&*cy-*h/2<180;
}
void mobs_draw(void){
  mobs_dirty=false;
  canvas_screen();
  for(int i=0;i<3;i++){
    Mob*m=&mob[i];int x,y,w,h;
    if(!m->hp||!mob_project(m,&x,&y,&w,&h)||!mob_visible(m))continue;
    if(y+h/2>=180)continue;
    int l=x-w/2,t=y-h/2;
    uint8_t col=m->kind==M_GRAZER?C_DKYELLOW:m->kind==M_WANDERER?C_GREEN:m->kind==M_EMBER?C_YELLOW:C_DARK;
    if(m->kind==M_GRAZER){
      fill(l,t+h/4,w,h/2,col);fill(l+w*2/3,t,w/3,h/2,C_LIGHT);
      fill(l+w/6,t+h*3/4,w/6,h/4,C_DARK);fill(l+w*2/3,t+h*3/4,w/6,h/4,C_DARK);
    }else if(m->kind==M_WYRM){
      fill(l,t+h/4,w/3,h/3,C_GRAY);fill(l+w*2/3,t+h/4,w/3,h/3,C_GRAY);
      fill(l+w/3,t+h/3,w/3,h/2,col);fill(x-w/8,t,w/4,h/3,C_DARK);
      fill(x-w/12,t+h/9,w/6,h/12,C_RED);
    }else{
      fill(l+w/5,t,w*3/5,h/4,col);
      fill(l,t+h/4,w,h/2,col);
      fill(l+w/6,t+h*3/4,w/4,h/4,C_DARK);fill(l+w*3/5,t+h*3/4,w/4,h/4,C_DARK);
      fill(x-w/6,t+h/10,w/3,h/12,C_BLACK);
    }
    if(m->kind!=M_GRAZER){
      int max=m->kind==M_WYRM?30:m->kind==M_EMBER?12:10;
      fill(l,t-5,w,3,C_BLACK);fill(l,t-5,w*m->hp/max,2,C_RED);
    }
  }
}
static void spawn_creature(Mob*m,int k){
  int px=FXI(pl.x),pz=FXI(pl.z);
  for(int j=0;j<10;j++){
    int x=px+rnd(13)-6,z=pz+rnd(13)-6;
    if(abs_i(x-px)+abs_i(z-pz)<4)continue;
    if(!in_win(x,FXI(pl.y),z))continue;
    int y=world_top(x,z);
    if(!mob_floor(x,y,z) || abs_i(y-FXI(pl.y))>4)continue;
    if(k==M_WYRM || k==M_EMBER) {
      if(in_win(x,y+2,z) && world_get(x,y+2,z)==B_AIR)y++;
    }
    *m=(Mob){x,z,(uint8_t)y,k==M_WYRM?30:k==M_EMBER?12:k==M_GRAZER?5:10,k};
    mobs_dirty=true;return;
  }
}
static void mobs_tick(void){
  if(world_busy() || (world_time&15))return;
  int px=FXI(pl.x),pz=FXI(pl.z),py=FXI(pl.y),r=realm_at(px);
  for(int i=0;i<3;i++){
    Mob*m=&mob[i];
    if(m->hp && (!in_win(m->x,m->y,m->z)||abs_i(m->x-px)+abs_i(m->z-pz)>14)){m->hp=0;mobs_dirty=true;}
    if(!m->hp){
      if(r==2){if(i==0 && !(pl.adventure&1))spawn_creature(m,M_WYRM);}
      else if(r==1){if(i==0 || (i==1 && abs_i(px-CINDER_X-10)<10))spawn_creature(m,M_EMBER);}
      else if(i==0 || i==1)spawn_creature(m,M_GRAZER);
      else if(world_time%24000>11500)spawn_creature(m,M_WANDERER);
      continue;
    }
    int dx=px-m->x,dz=pz-m->z,dist=abs_i(dx)+abs_i(dz);
    if(m->kind!=M_GRAZER && dist<=(m->kind==M_EMBER?3:2) && abs_i(m->y-py)<=2 && mob_visible(m)){
      if(!pl.mode)player_hurt(m->kind==M_WYRM?3:m->kind==M_EMBER?2:1);
      continue;
    }
    int x=m->x,z=m->z;
    if(m->kind==M_GRAZER){if(rnd(3))continue;if(rnd(2))x+=rnd(3)-1;else z+=rnd(3)-1;}
    else if(abs_i(dx)>=abs_i(dz))x+=(dx>0)-(dx<0);else z+=(dz>0)-(dz<0);
    if(x==px&&z==pz)continue;
    int y=m->y;
    if(m->kind==M_WYRM || m->kind==M_EMBER){
      int target=py+(m->kind==M_WYRM?1:0);
      if(y<target)y++;else if(y>target)y--;
      if(!in_win(x,y,z)||world_get(x,y,z)!=B_AIR||world_get(x,y+1,z)!=B_AIR)continue;
    }else if(!mob_floor(x,y,z)){
      if(mob_floor(x,y+1,z))y++;
      else if(mob_floor(x,y-1,z))y--;
      else continue;
    }
    if(x!=m->x||z!=m->z||y!=m->y){m->x=x;m->z=z;m->y=(uint8_t)y;mobs_dirty=true;}
  }
}
static bool mob_attack(void){
  int best=-1,dist=99;
  for(int i=0;i<3;i++){
    Mob*m=&mob[i];int x,y,w,h;
    if(!m->hp)continue;
    int d=abs_i(m->x-FXI(pl.x))+abs_i(m->z-FXI(pl.z))+abs_i(m->y-FXI(pl.y));
    if(d>5||d>=dist||!mob_project(m,&x,&y,&w,&h)||abs_i(x-160)>w/2||abs_i(y-120)>h/2||!mob_visible(m))continue;
    best=i;dist=d;
  }
  if(best<0)return false;
  Mob*m=&mob[best];int id=held()->id;
  int dmg=id>=IT0?it_dmg[id-IT0]:1;
  if(pl.mode)dmg=30;
  if(dmg>=m->hp){
    m->hp=0;
    if(!pl.mode){
      if(m->kind==M_GRAZER){inv_add(I_RATION,1,0);gui_message("Field ration collected");}
      else if(m->kind==M_EMBER){inv_add(I_EMBER,1,0);gui_message("Ember seal collected");xp_add(3);}
      else if(m->kind==M_WYRM){pl.adventure|=1;xp_add(20);gui_message("Wyrm defeated! Use return gate");}
      else {inv_add(I_COAL,1,0);xp_add(2);}
    } else if(m->kind==M_WYRM)pl.adventure|=1;
  }else m->hp-=dmg;
  wear();pl.swing=6;mobs_dirty=true;return true;
}
static bool take_item(int id){
  for(int i=0;i<36;i++)if(pl.inv[i].id==id && pl.inv[i].n){
    if(!--pl.inv[i].n)pl.inv[i]=(Stack){0};return true;
  }
  return false;
}
static void travel(int r){
  int x=r==1?CINDER_X:r==2?SKY_X:pl.spawn_x,z=r?-3:pl.spawn_z;
  int y=r==1?25:r==2?33:pl.spawn_y;
  pl.x=(fx)x*FX1+FX1/2;pl.y=(fx)y*FX1;pl.z=(fx)z*FX1+FX1/2;
  pl.vx=pl.vy=pl.vz=0;pl.fall_from=-1;pl.flying=false;pl.yaw=0;pl.pitch=0;
  pl.hit_face=-1;pl.break_ticks=0;pl.hurt_time=10;
  mobs_reset();world_center(x,y,z,true);render_sky_palette();render_stale=1;
  gui_message(r==1?"Cinder Depths":r==2?"Sky Expanse":"Returned to surface");
}
static bool gate_use(int b){
  int r=realm_at(FXI(pl.x)),x=pl.hit_x,z=pl.hit_z,y=pl.hit_y;
  if(r==0 && ((b==B_GOLD_BLOCK && x==pl.spawn_x+10 && z==pl.spawn_z && y==20) || b==B_OBSIDIAN)){
    if(b==B_OBSIDIAN && !pl.mode && held()->id!=I_GOLD_INGOT)return false;
    if(b==B_OBSIDIAN && !pl.mode)take_item(I_GOLD_INGOT);
    travel(1);return true;
  }
  if(r && b==B_GOLD_BLOCK && z==0 && x==(r==1?CINDER_X:SKY_X)){
    if(r==2 && (pl.adventure&1) && !(pl.adventure&4)){
      if(inv_add(I_GLIDER,1,0)){gui_message("Make room for your glider");return true;}
      pl.adventure|=4;gui_message("Sky glider collected!");return true;
    }
    travel(0);return true;
  }
  if(r==1 && b==B_DIAMOND_BLOCK && x==CINDER_X+10 && z==8){
    if(!pl.mode&&!take_item(I_EMBER)){gui_message("An ember seal opens this gate");return true;}
    travel(2);return true;
  }
  if(r==2 && b==B_LAPIS_BLOCK && x==SKY_X && z==23){
    if(!(pl.adventure&1)&&!pl.mode){gui_message("Defeat the sky wyrm first");return true;}
    if(!(pl.adventure&2) && !inv_add(I_ALLOY,1,0)){pl.adventure|=2;gui_message("Sky vault treasure collected");}
    else gui_message("Vault already claimed or bag full");
    return true;
  }
  if(b==B_IRON_BLOCK && (held()->id==I_DIAMOND_SWORD || held()->id==I_DIAMOND_PICKAXE)){
    if(!pl.mode&&!take_item(I_ALLOY)){gui_message("Need cinder alloy for upgrade");return true;}
    held()->id=held()->id==I_DIAMOND_SWORD?I_ALLOY_BLADE:I_ALLOY_PICK;held()->dmg=0;
    gui_message("Alloy upgrade complete");return true;
  }
  return false;
}

/* A small orchard: oak saplings planted in survival can mature into harvestable shrubs.
 * One growth at most per interval; reuse the edit log, without allocating a crop map. */
static bool orchard_soil(int x, int y, int z) {
  int b = world_get(x, y - 1, z);
  return b == B_GRASS || b == B_DIRT || b == B_GRASS_SNOWED;
}
static void orchard_tick(void) {
  if (pl.mode || (world_time & 511) || world_busy()) return;
  for (unsigned i = 0; i < n_edits; i++) {
    const Edit *e = &edits[i];
    if (e->b != B_SAPLING_OAK) continue;
    int x = e->x, y = e->y, z = e->z;
    if (!in_win(x, y, z) || y <= win_y || world_get(x, y, z) != B_SAPLING_OAK ||
        !orchard_soil(x, y, z) || (world_light(x, y, z) & 15) < 10) continue;
    /* Do not grow a solid shrub through the player. */
    if (FXI(pl.x - W2) <= x && FXI(pl.x + W2) >= x &&
        FXI(pl.y) <= y && FXI(pl.y + BOX_H) >= y &&
        FXI(pl.z - W2) <= z && FXI(pl.z + W2) >= z) continue;
    world_set(x, y, z, B_LEAVES_OAK);
    break;
  }
}
static void use(void) {
  Stack *h = held();
  if (!pl.mode && (h->id == I_APPLE || h->id == I_RATION) && h->n) {
    if (pl.food < 20) {
      int gain=h->id==I_RATION?8:5;
      pl.food = pl.food+gain>20?20:pl.food+gain;
      if (!--h->n) *h = (Stack){0};
      pl.swing = 6;
      gui_message("Energy restored");
    } else gui_message("Energy full");
    return;
  }
  if (pl.hit_face < 0) return;
  int b = world_get(pl.hit_x, pl.hit_y, pl.hit_z);
  if (!pl.sneaking) {
    if(gate_use(b))return;
    if (!pl.mode && b == B_LEAVES_OAK &&
        world_edited(pl.hit_x, pl.hit_y, pl.hit_z) &&
        orchard_soil(pl.hit_x, pl.hit_y, pl.hit_z)) {
      if (inv_add(I_APPLE, 1, 0)) { gui_message("Inventory full"); return; }
      world_set(pl.hit_x, pl.hit_y, pl.hit_z, B_SAPLING_OAK);
      xp_add(2);
      pl.swing = 6;
      gui_message("Orchard harvested");
      return;
    }
    if (b == B_CRAFTING_TABLE) { gui_open(GUI_CRAFTING); return; }
    if (b == B_FURNACE || b == B_FURNACE_LIT || b == B_CHEST) {
      extern Tile *gui_tile;
      gui_tile = tile_at(pl.hit_x, pl.hit_y, pl.hit_z);
      if (!gui_tile) gui_tile = tile_new(pl.hit_x, pl.hit_y, pl.hit_z, b == B_CHEST ? B_CHEST : B_FURNACE, 3);
      if (gui_tile) gui_open(b == B_CHEST ? GUI_CHEST : GUI_FURNACE);
      return;
    }
  }
  place(pl.hit_x, pl.hit_y, pl.hit_z, pl.hit_face);
}

/* ---------------------------------------------------------------- a tick */
void player_spawn(void) {
  pl.x = (fx)pl.spawn_x * FX1 + FX1 / 2;
  pl.z = (fx)pl.spawn_z * FX1 + FX1 / 2;
  pl.y = (fx)pl.spawn_y * FX1;
  pl.vx = pl.vy = pl.vz = 0;
  pl.health = 20, pl.air = 300, pl.dead = false, pl.fall_from = -1;
  pl.food = 20; pl.effort = 0; pl.regen = 0; pl.hurt_time=0;
  mobs_reset();
  pl.hit_face = -1;
  pl.break_ticks = 0;
}

static int last_attack;
void player_tick(uint32_t keys, uint32_t pressed) {
  if (pl.dead) return;
  if (pl.hurt_time) pl.hurt_time--;
  if (pl.swing) pl.swing--;
  /* looking: the arrows (180 degrees a second at the top speed, easing in) */
  /* (done each frame in main.c) */
  /* the hotbar */
  for (int k = 0; k < 9; k++)
    if (pressed & K_SLOT(k)) pl.slot = k;
  int fw = (keys & K_FWD ? 98 : 0) - (keys & K_BACK ? 98 : 0);
  int st = (keys & K_SLEFT ? 98 : 0) - (keys & K_SRIGHT ? 98 : 0);
  pl.sneaking = (keys & K_SNEAK) && !pl.flying;
  if (pl.sneaking) fw = fw * 3 / 10, st = st * 3 / 10;
  /* sprinting: del, or forward twice quickly */
  if (pressed & K_FWD) {
    if (pl.fwd_tap > 0 && !pl.sneaking) pl.sprinting = true;
    pl.fwd_tap = 7;
  }
  if (pl.fwd_tap) pl.fwd_tap--;
  if ((keys & K_SPRINT) && fw > 0 && !pl.sneaking) pl.sprinting = true;
  if (fw <= 0 || pl.sneaking || (!pl.mode && pl.food < 3)) pl.sprinting = false;
  /* flying: jump twice in Creative */
  if (pl.mode && (pressed & K_JUMP)) {
    if (pl.jump_wait > 0) pl.flying = !pl.flying, pl.jump_wait = 0, pl.vy = 0;
    else pl.jump_wait = 7;
  }
  if (pl.jump_wait) pl.jump_wait--;
  pl.in_water = in_block(B_WATER);
  pl.in_lava = in_block(B_LAVA);
  fx fall_y = pl.y;
  if (pl.flying) {
    move_flying(st, fw, pl.sprinting ? C(0.1) : C(0.05));
    if (keys & K_JUMP) pl.vy += C(0.15);
    if (keys & K_SNEAK) pl.vy -= C(0.15);
    move(pl.vx, pl.vy, pl.vz);
    pl.vy = pl.vy * 6 / 10;
    pl.vx = pl.vx * 3727 / 4096, pl.vz = pl.vz * 3727 / 4096;
    if (pl.on_ground) pl.flying = false;
  } else if (pl.in_water || pl.in_lava) {
    move_flying(st, fw, C(0.02));
    if (keys & K_JUMP) pl.vy += C(0.04);
    move(pl.vx, pl.vy, pl.vz);
    int k = pl.in_water ? 3277 : 2048;   /* 0.8, 0.5 */
    pl.vx = pl.vx * k / 4096, pl.vy = pl.vy * k / 4096, pl.vz = pl.vz * k / 4096;
    pl.vy -= C(0.02);
    pl.fall_from = -1;
  } else {
    /* on the ground: 0.1 (x 1.3 sprinting) x 0.16277 / 0.546^3; in the air 0.02 (0.026) */
    fx f;
    if (pl.on_ground) f = pl.sprinting ? C(0.13) : C(0.1);
    else f = pl.sprinting ? C(0.026) : C(0.02);
    move_flying(st, fw, f);
    if ((keys & K_JUMP) && pl.on_ground) {
      pl.vy = C(0.42);
      if (pl.sprinting) {
        pl.vx -= (fx)fsin(pl.yaw) * C(0.2) >> 14;
        pl.vz += (fx)fcos(pl.yaw) * C(0.2) >> 14;
      }
    }
    move(pl.vx, pl.vy, pl.vz);
    pl.vy = (pl.vy - C(0.08)) * 4014 / 4096;
    if(held()->id==I_GLIDER && (keys & K_JUMP) && !pl.on_ground && pl.vy< -C(0.06)){
      pl.vy=-C(0.06);pl.fall_from=-1;
      move_flying(st,fw,C(0.12));
    }
    int fr = pl.on_ground ? 2236 : 3727;   /* 0.546, 0.91 */
    pl.vx = pl.vx * fr / 4096, pl.vz = pl.vz * fr / 4096;
  }
  /* falling: the height fallen, the damage on landing (more than 3 blocks) */
  if (pl.on_ground || pl.flying || pl.mode) {
    if (pl.fall_from >= 0 && !pl.flying) {
      int dmg = (int)((pl.fall_from - pl.y + FX1 - 1) / FX1) - 3;
      if (dmg > 0 && !pl.in_water) player_hurt(dmg);
    }
    pl.fall_from = -1;
  } else if (pl.vy < 0 && pl.fall_from < 0) pl.fall_from = (int32_t)fall_y;
  if (pl.fall_from >= 0 && pl.y > pl.fall_from) pl.fall_from = (int32_t)pl.y;
  /* breath, lava, the void */
  int head = world_get(FXI(pl.x), FXI(pl.y + C(1.62)), FXI(pl.z));
  if (head == B_WATER && !pl.mode) {
    if (--pl.air <= -20) pl.air = 0, player_hurt(2);
  } else pl.air = 300;
  if (pl.in_lava && !(world_time & 7)) player_hurt(4);
  if (pl.y < -FX1 * 8) player_hurt(4);
  if (realm_at(FXI(pl.x))==2 && pl.y<FX1*3){travel(0);return;}
  if (!pl.mode) {
    /* Walking and mining drain slowly; sprinting drains faster. No idle drain. */
    if (pl.food && (fw || st || (keys & K_ATTACK))) {
      pl.effort += pl.sprinting ? 4 : 1;
      if (pl.effort >= 600) { pl.effort -= 600; pl.food--; }
    }
    if (pl.food >= 12 && pl.health < 20 && pl.health > 0) {
      if (++pl.regen >= 120) { pl.health++; pl.regen = 0; pl.food--; }
    } else pl.regen = 0;
    orchard_tick();
  }
  mobs_tick();
  /* the block looked at */
  int hx = 0, hy = 0, hz = 0, hf = -1;
  int hb = ray_pick(pl.mode ? FX1 * 5 : FX1 * 9 / 2, &hx, &hy, &hz, &hf);
  if (!hb) hf = -1;
  if (hf < 0 || hx != pl.hit_x || hy != pl.hit_y || hz != pl.hit_z) pl.break_ticks = 0;
  pl.hit_x = hx, pl.hit_y = hy, pl.hit_z = hz, pl.hit_face = hf;
  /* mining: hold 2nd */
  if (last_attack) last_attack--;
  if ((keys & K_ATTACK) && !last_attack && mob_attack()) {
    last_attack=10;pl.break_ticks=0;
  } else if ((keys & K_ATTACK) && hf >= 0) {
    if (!pl.swing) pl.swing = 6;
    int t = break_time(hb);
    if (t >= 0 && !last_attack) {
      pl.break_need = t;
      if (++pl.break_ticks > t) {
        break_block(hx, hy, hz);
        pl.break_ticks = 0;
        last_attack = pl.mode ? 5 : 0;
      }
    }
  } else pl.break_ticks = 0;
  if (pressed & K_USE) use();
  if (pressed & K_PICK && hf >= 0 && hb < B_N && pl.mode) {
    Stack *h = held();
    h->id = (uint8_t)hb, h->n = 1, h->dmg = 0;
  }
  if (pressed & K_DROP) {
    Stack *h = held();
    if (h->id && !--h->n) h->id = 0;
  }
}
