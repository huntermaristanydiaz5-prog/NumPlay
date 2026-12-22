from pathlib import Path
p=Path('games/undertale/src/main.c')
s=p.read_text().replace('static int play_ut(void) {','static int play_ut(void) {\n extern unsigned char diag[256];').replace('perf_frames++;','''perf_frames++;
      for(int i=0;i<256;i++) for(int j=0;j<8;j++) ((volatile unsigned char*)0xd40000)[i+j*320]=(diag[i]>>j&1)?255:0;
      diag[16]=0;''').replace('PIN void utenter_c','unsigned char diag[256];\nPIN void utenter_c').replace('    change_page(*desc);','''    if (*desc!=utactive && diag[16]<78) { unsigned i=17+3*diag[16]++; memcpy(diag+i,desc,3); }
    change_page(*desc);''')
p.write_text(s)
p=p.parent/'battle.c'
s=p.read_text().replace('  const MonDef *d = m->def;\n  if (m->gone','''  const MonDef *d = m->def;
  extern unsigned char diag[256];
  diag[0]=m->x;diag[1]=m->y;diag[2]=m->alive;diag[3]=m->gone;diag[4]=m->fade;diag[5]=d->spr_idle;diag[6]=m->spr_override;diag[7]=!!d->draw;
  if (m->gone''')
p.write_text(s)
p=p.parent/'gfx.c'
s=p.read_text().replace('  if (!alpha || !frame_get(s, i, &f)) return;', '''  extern unsigned char diag[256];
  if(s==42) diag[8]++;
  if (!alpha || !frame_get(s, i, &f)) return;
  if(s==42){diag[9]++;diag[10]=f.w;diag[11]=f.h;diag[12]=x;diag[13]=y;}''')
p.write_text(s)
p=Path(__file__).parent/'bank.py'
with p.open('a') as f:f.write("\nfor a in starts:\n if points[a].startswith('.text._'): print('TRACE',where[a][1],where[a][2],points[a],length[a])\n")
