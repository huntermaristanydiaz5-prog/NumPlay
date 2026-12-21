/* Starling Circuit: original miniature story RPG for the TI-84 Plus CE.
   All rooms, characters, sprites and dialogue are original. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#ifdef HOST
#include <assert.h>
#include <stdio.h>
#else
#include <graphx.h>
#include <keypadc.h>
#include <fileioc.h>
#include <time.h>
#endif
enum { L=1,R=2,U=4,D=8,OK=16,BACK=32,QUIT=64 };
enum { TITLE, WALK, TALK, CHOICE, TIMING, DODGE, LOST, WON };
enum { INK, PANEL, SLATE, EDGE, PAPER, GOLD, AQUA, GREEN, RED, PLUM, BLUE, DARK, ORANGE, CLOUD, PINK, WHITE };
#define ROOMS 7
#define W 18
#define H 11
typedef struct { uint8_t room,x,y,hp,tonic,lights,peace,bits; } Save;
static Save s;
static uint8_t screen, menu, trust, enemyhp, enemymax, turn, phase, hurt, tick, dialogue, dlgNext;
static int ax,ay,timer,dodgeClock,marker,md;
typedef struct { int16_t x,y; int8_t vx,vy; uint8_t live; } Shot;
static Shot shots[18];
static uint32_t rng=0x725EBC9u;
static const char *const rooms[ROOMS]={"Arrival platform","Mirror gallery","Rain garden","Signal bridge","Clock archive","Cloud engine","Dawn chamber"};
static const char *const enemies[ROOMS]={"","Prism moth","Puddle scout","","Archivist","Storm sentinel","The dim beacon"};
static const char *const hints[ROOMS]={"Talk to the amber station.","Inspect the prism, then find the moth.","Two garden valves feed one stream.","Switch tiles: amber, teal, violet.","Find the archive attendant.","Talk to the storm sentinel.","Restore the beacon before dawn."};
static const char *const intro[ROOMS]={"A lost signal calls from the old observatory.","The prism hums. A small moth blocks the path.","A scout guards the dry garden stream.","Three broken relays need the right sequence.","An archivist asks why you came here.","A storm sentinel tests your resolve.","The beacon has forgotten how to shine."};
static const char *const gent[ROOMS]={"","You lower your lantern. The moth calms.","You offer to share the garden water.","","You tell the archivist about the lost signal.","You match the sentinel's steady rhythm.","You remind the beacon of the morning sky."};
static const char *const fin[ROOMS]={"Station online. Follow the light east.","The prism casts a golden path.","The garden sings with water again.","Signal bridge restored.","The archive unlocks the upper stair.","The engine steadies as the wind clears.","The observatory shines!"};
static const uint8_t ehp[ROOMS]={0,12,17,0,22,28,38};
static unsigned rnd(unsigned n){rng ^=rng<<13;rng^=rng>>17;rng^=rng<<5;return (unsigned)(rng% n);}
static int ab(int x){return x<0?-x:x;}
static void reset(void){memset(&s,0,sizeof(s));s.x=2;s.y=5;s.hp=24;s.tonic=3;screen=WALK;menu=0;tick=0;}
static bool done(void){return (s.lights & (1u<<s.room))!=0;}
static bool wall(int x,int y){
 if(x<=0||x>=W-1||y<=0||y>=H-1)return true;
 switch(s.room){
 case 1:return (x==7||x==11)&&(y==2||y==3||y==7||y==8);
 case 2:return (y==3||y==7)&&x>=5&&x<=13&&x!=9;
 case 3:return (x==6||x==12)&&y!=5;
 case 4:return (y==2||y==8)&&x>=4&&x<=14;
 case 5:return (x==5||x==13)&&(y<4||y>6);
 case 6:return x==9&&(y==2||y==8);
 default:return (x==4||x==13)&&(y==2||y==8);
 }
}
static void say(uint8_t line,uint8_t next){dialogue=line;dlgNext=next;screen=TALK;}
static void complete(bool peaceful){
 s.lights|=(uint8_t)(1u<<s.room);if(peaceful)s.peace++;s.hp=s.hp>20?24:s.hp+4;
 if(s.room==2||s.room==4)s.tonic=s.tonic<6?s.tonic+1:s.tonic;
 say(2,s.room==6?WON:WALK);
}
static void encounter(void){enemymax=enemyhp=ehp[s.room];trust=0;turn=0;menu=0;screen=CHOICE;}
static void beginDodge(void){
 screen=DODGE;ax=157;ay=154;dodgeClock=0;hurt=0;memset(shots,0,sizeof shots);
}
static void spawn(void){
 int i;for(i=0;i<18;i++)if(!shots[i].live)break;if(i==18)return;
 Shot*q=&shots[i];q->live=1;
 unsigned side=rnd(4);int speed=2+(s.room>=4);
 if(side==0){q->x=61;q->y=105+rnd(95);q->vx=speed;q->vy=(int)rnd(3)-1;}
 else if(side==1){q->x=258;q->y=105+rnd(95);q->vx=-speed;q->vy=(int)rnd(3)-1;}
 else if(side==2){q->x=65+rnd(188);q->y=103;q->vx=(int)rnd(3)-1;q->vy=speed;}
 else{q->x=65+rnd(188);q->y=201;q->vx=(int)rnd(3)-1;q->vy=-speed;}
}
static void dodge(unsigned keys){
 if(keys&L)ax-=3;if(keys&R)ax+=3;if(keys&U)ay-=3;if(keys&D)ay+=3;
 if(ax<65)ax=65;if(ax>254)ax=254;if(ay<107)ay=107;if(ay>198)ay=198;
 if(hurt)hurt--;
 if(dodgeClock%((s.room>=5)?6:9)==0)spawn();
 for(int i=0;i<18;i++)if(shots[i].live){
  Shot*q=&shots[i];q->x+=q->vx;q->y+=q->vy;
  if(q->x<59||q->x>260||q->y<101||q->y>204){q->live=0;continue;}
  if(ab(q->x-ax)<7&&ab(q->y-ay)<7&&!hurt){s.hp=s.hp>2?s.hp-2:0;hurt=18;q->live=0;}
 }
 if(!s.hp){screen=LOST;return;}
 if(++dodgeClock>=110+s.room*8){turn++;screen=CHOICE;}
}
static bool near(int x,int y){return ab(x-s.x)+ab(y-s.y)<=1;}
static void interact(void){
 if(near(16,5)&&done()){
  if(s.room<6){s.room++;s.x=2;s.y=5;s.bits=0;say(0,WALK);}else screen=WON;
  return;
 }
 if(done())return;
 if(s.room==0&&near(9,5)){complete(false);return;}
 if(s.room==2){
  if(near(4,5)){s.bits|=1;say(3,WALK);return;}
  if(near(14,5)){s.bits|=2;say(3,WALK);return;}
 }
 if(s.room==3){
  int k=near(4,5)?1:near(9,5)?2:near(14,5)?3:0;
  if(k){if(k==s.bits+1)s.bits++;else s.bits=0;
   if(s.bits==3)complete(false);else say(s.bits?3:4,WALK);return;}
 }
 if(s.room==1&&near(4,5)){s.bits|=1;say(3,WALK);return;}
 if(ehp[s.room]&&near(s.room==1?13: s.room==2?9: 11,5)){
  if((s.room==1&&!(s.bits&1))||(s.room==2&&(s.bits&3)!=3)){say(4,WALK);return;}
  say(0,CHOICE);return;
 }
}
static void advance(unsigned keys,unsigned pressed){
 if(screen==TITLE){if(pressed&OK)screen=WALK;return;}
 if(screen==WON){if(pressed&OK){reset();say(0,WALK);}return;}
 if(screen==LOST){if(pressed&OK){s.hp=24;s.x=2;s.y=5;screen=WALK;}return;}
 if(screen==TALK){if(pressed&(OK|BACK)){if(dlgNext==CHOICE)encounter();else screen=dlgNext;}return;}
 if(screen==WALK){
  if(++tick>=4){tick=0;int x=s.x,y=s.y;if(keys&L)x--;else if(keys&R)x++;else if(keys&U)y--;else if(keys&D)y++;
   if(!wall(x,y)){s.x=x;s.y=y;}}
  if(pressed&OK)interact();return;
 }
 if(screen==CHOICE){
  if(pressed&L)menu=(menu+3)%4;if(pressed&R)menu=(menu+1)%4;
  if(!(pressed&OK))return;
  if(menu==0){screen=TIMING;marker=0;md=5;timer=0;}
  else if(menu==1){if(++trust>=3+(s.room>=5))complete(true);else {say(1,DODGE);beginDodge();screen=TALK;}}
  else if(menu==2){if(s.tonic){s.tonic--;s.hp=s.hp>14?24:s.hp+10;}beginDodge();}
  else{if(trust>=2+(s.room>=5))complete(true);else beginDodge();}
  return;
 }
 if(screen==TIMING){
  marker+=md;if(marker>=188){marker=188;md=-5;}if(marker<=0){marker=0;md=5;}
  if((pressed&OK)||++timer>=75){int d=ab(marker-94),n=d<12?9:d<35?6:3;
   enemyhp=enemyhp>n?enemyhp-n:0;if(!enemyhp)complete(false);else beginDodge();}
  return;
 }
 if(screen==DODGE)dodge(keys);
}
#ifndef HOST
static const uint16_t palette[16]={0x0421,0x14A7,0x256B,0x3DD3,0x6B7B,0x7E23,0x3FBD,0x2F0E,0x7810,0x4D56,0x25B5,0x0C64,0x7D08,0x57FF,0x7DFF,0x7FFF};
static void rect(int x,int y,int w,int h,uint8_t c){gfx_SetColor(c);gfx_FillRectangle(x,y,w,h);}
static void text(int x,int y,const char*t,uint8_t c){gfx_SetTextFGColor(c);gfx_PrintStringXY(t,x,y);}
static void number(int x,int y,unsigned n,uint8_t c){gfx_SetTextFGColor(c);gfx_SetTextXY(x,y);gfx_PrintUInt(n,1);}
static void frame(int x,int y,int w,int h,uint8_t c){rect(x,y,w,h,c);rect(x+2,y+2,w-4,h-4,INK);}
static void player(int x,int y){rect(x+4,y+1,8,8,GOLD);rect(x+2,y+8,12,7,AQUA);rect(x+5,y+4,2,2,INK);rect(x+10,y+4,2,2,INK);rect(x+3,y+14,4,2,PAPER);rect(x+9,y+14,4,2,PAPER);}
static void creature(int x,int y,int size){
 uint8_t c=(s.room%2)?PLUM:AQUA;rect(x-size/2,y-size/4,size,size/2,c);
 rect(x-size/4,y-size/2,size/2,size/2,GOLD);
 rect(x-size/7,y-size/3,size/12+1,size/11+1,INK);rect(x+size/12,y-size/3,size/12+1,size/11+1,INK);
 rect(x-size/2,y+size/4,size/4,size/4,EDGE);rect(x+size/4,y+size/4,size/4,size/4,EDGE);
}
static void stats(void){
 rect(0,0,320,25,PANEL);text(8,8,rooms[s.room],PAPER);
 text(182,8,"HP",AQUA);number(206,8,s.hp,PAPER);text(229,8,"/24",PAPER);
 text(264,8,"L",GOLD);number(280,8,s.tonic,PAPER);
}
static void world(void){
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){
  int px=16+x*16,py=32+y*16;
  rect(px,py,16,16,wall(x,y)?SLATE:((x+y)&1?DARK:INK));
  if(wall(x,y))rect(px+1,py+1,14,3,EDGE);
 }
 int base=32+5*16;
 rect(16+16*16+3,base+1,10,14,done()?GREEN:RED);
 if(s.room==0)rect(16+9*16+2,base+2,12,12,done()?GREEN:GOLD);
 if(s.room==1)rect(16+4*16+4,base+3,8,10,(s.bits&1)?GREEN:GOLD);
 if(s.room==2){rect(16+4*16+3,base+3,10,10,(s.bits&1)?GREEN:BLUE);rect(16+14*16+3,base+3,10,10,(s.bits&2)?GREEN:BLUE);}
 if(s.room==3)for(int k=0;k<3;k++)rect(16+(4+k*5)*16+3,base+3,10,10,s.bits>k?GREEN:(k==0?GOLD:k==1?AQUA:PLUM));
 if(ehp[s.room]&&!done())creature(16+(s.room==1?13:s.room==2?9:11)*16+8,base+8,14);
 player(16+s.x*16,32+s.y*16);
 rect(0,212,320,28,PANEL);text(7,217,hints[s.room],PAPER);
}
static void render(void){
 gfx_FillScreen(INK);
 if(screen==TITLE){
  gfx_SetTextScale(2,2);text(31,43,"STARLING CIRCUIT",GOLD);gfx_SetTextScale(1,1);
  for(int i=0;i<7;i++){rect(40+i*35,93,18,18,(s.lights&(1<<i))?GREEN:SLATE);rect(43+i*35,96,12,3,CLOUD);}
  text(36,132,"A signal lost. A city of stars.",PAPER);
  text(50,171,"2ND / ENTER: start or resume",AQUA);
  text(50,193,"MODE: save and exit",PAPER);
 }else if(screen==WALK){stats();world();}
 else if(screen==TALK){
  stats();world();frame(8,160,304,70,EDGE);
  const char *t=dialogue==0?intro[s.room]:dialogue==1?gent[s.room]:dialogue==2?fin[s.room]:dialogue==3?"The mechanism answers your touch.":"Something else needs your attention.";
  /* wrap on spaces into two rows */
  char line[36];unsigned l=0,row=0;while(*t&&row<3){unsigned k=0,last=0;while(t[k]&&k<34){if(t[k]==' ')last=k;k++;}if(t[k]&&last)k=last;memcpy(line,t,k);line[k]=0;text(17,172+row*13,line,PAPER);t+=k;while(*t==' ')t++;row++;l+=k;}
  text(224,215,"2ND >",AQUA);
 }else if(screen==LOST||screen==WON){
  gfx_SetTextScale(2,2);text(32,65,screen==WON?"DAWN RESTORED":"SIGNAL FADED",screen==WON?GOLD:RED);gfx_SetTextScale(1,1);
  if(screen==WON){text(40,116,"Encounters resolved peacefully:",PAPER);number(250,116,s.peace,GREEN);}
  else text(34,125,"Try the room again with full health.",PAPER);
  text(60,175,"2ND to continue",AQUA);
 }else{
  stats();creature(160,61,55);text(8,39,enemies[s.room],PAPER);rect(211,43,95,6,SLATE);rect(211,43,95*enemyhp/enemymax,6,GREEN);
  if(screen==DODGE){
   frame(59,101,202,104,EDGE);
   for(int i=0;i<18;i++)if(shots[i].live){Shot*q=&shots[i];rect(q->x-2,q->y-2,5,5,(i&1)?ORANGE:CLOUD);}
   if(!(hurt&2)){rect(ax-3,ay-3,7,7,AQUA);rect(ax-1,ay-1,3,3,WHITE);}
   text(8,218,"Avoid the sparks",PAPER);
  }else if(screen==TIMING){
   text(64,119,"Time your lantern pulse!",GOLD);
   frame(61,144,198,18,EDGE);rect(148,148,24,10,GREEN);rect(64+marker,145,3,16,WHITE);
   text(82,186,"Press 2ND at the center",PAPER);
  }else{
   text(29,104,"Choose how to resolve this signal.",PAPER);
   text(29,125,"Rapport:",AQUA);number(103,125,trust,GOLD);
   static const char *const buttons[]={"Pulse","Listen","Tonic","Release"};
   for(int i=0;i<4;i++){rect(5+i*79,183,73,35,menu==i?GOLD:SLATE);text(11+i*79,196,buttons[i],menu==i?INK:PAPER);}
  }
 }
 gfx_SwapDraw();
}
static bool load(void){
 uint8_t h=ti_Open("STRLNSV","r");if(!h)return false;Save in;bool good=ti_Read(&in,sizeof in,1,h)==1;ti_Close(h);
 if(!good||in.room>=ROOMS||in.x<1||in.x>16||in.y<1||in.y>9||!in.hp||in.hp>24||in.tonic>6)return false;
 s=in;return true;
}
static void save(void){uint8_t h=ti_Open("STRLNSV","w");if(h){ti_Write(&s,sizeof s,1,h);ti_SetArchiveStatus(true,h);ti_Close(h);}}
static unsigned keys(void){kb_Scan();unsigned k=0;if(kb_Data[7]&kb_Left)k|=L;if(kb_Data[7]&kb_Right)k|=R;if(kb_Data[7]&kb_Up)k|=U;if(kb_Data[7]&kb_Down)k|=D;if((kb_Data[1]&kb_2nd)||(kb_Data[6]&kb_Enter))k|=OK;if(kb_Data[6]&kb_Clear)k|=BACK;if((kb_Data[1]&kb_Mode)||kb_On)k|=QUIT;return k;}
int main(void){
 reset();load();screen=TITLE;gfx_Begin();gfx_SetPalette(palette,sizeof palette,0);gfx_SetDrawBuffer();gfx_SetTextBGColor(INK);gfx_SetTextTransparentColor(INK);
 unsigned prev=0;clock_t last=clock();
 while(1){unsigned k=keys();if(k&QUIT)break;
  if((uint32_t)(clock()-last)<1092u)continue;last=clock();advance(k,k&~prev);prev=k;render();}
 gfx_End();if(s.hp==0)s.hp=24;save();return 0;
}
#else
int main(void){
 reset();s.x=9;interact();assert(done());advance(OK,OK);s.x=15;interact();assert(s.room==1);advance(OK,OK);
 s.x=4;interact();assert(s.bits==1);advance(OK,OK);s.x=13;interact();advance(OK,OK);assert(screen==CHOICE);
 menu=1;for(int j=0;j<3;j++){screen=CHOICE;advance(OK,OK);}assert(done());
 s.room=3;s.lights=0;s.bits=0;s.x=4;interact();s.x=9;interact();s.x=14;interact();assert(done());
 s.room=6;s.lights=0;encounter();for(int i=0;i<5;i++){screen=CHOICE;menu=0;advance(OK,OK);marker=94;advance(OK,OK);}assert(done());advance(OK,OK);assert(screen==WON);
 s.hp=24;beginDodge();for(int j=0;j<170 && screen==DODGE;j++)dodge((j%50<25)?L:R);assert(screen==CHOICE||screen==LOST);
 puts("PASS: rooms, relay puzzle, peaceful encounters, timing combat, finale, dodge");return 0;
}
#endif
