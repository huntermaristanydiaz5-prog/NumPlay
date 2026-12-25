"""Postlink CE game code into swappable windows. Run inside CE_DIR."""
from pathlib import Path
from elftools.elf.elffile import ELFFile
from collections import Counter
from bisect import bisect_right
from struct import pack
import re,subprocess,sys
from pack_ce import appvar

out=Path('bin')
elf=ELFFile(open(out/'UNDERTAL.obj','rb'))
symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols() if s.name}
base=0xd1a87f
def word(n):return n.to_bytes(3,'little')
def u16(n):return pack('<H',n)
image=bytearray(550000)
def addr(name): return elf.get_section_by_name(name)['sh_addr']
def size(name): return elf.get_section_by_name(name)['sh_size']
for name in ['.header','.init','.text','.rodata','.data']:
    a=addr(name)-base
    image[a:a+size(name)]=elf.get_section_by_name(name).data()
end=addr('.data')+size('.data')
rel=[]
for section in elf.iter_sections():
    if section['sh_type']=='SHT_RELA':
        for r in section.iter_relocations():
            a=r['r_offset']
            if base<=a<end:
                rel.append((a,r['r_info_type'],int.from_bytes(image[a-base:a-base+3],'little')))
print('Relocations',Counter(t for a,t,v in rel),flush=True)
maptxt=(out/'UNDERTAL.map').read_text()
def parts(name):
    lo=addr(name)
    hi=lo+size(name)
    points={lo:name}
    for key,p,n in re.findall(r'^ (\.\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)',maptxt,re.M):
        p=int(p,16)
        if lo<=p<hi and int(n,16):
            points[p]=key
    return points
points={base:'startup',**parts('.text'),**parts('.rodata'),addr('.data'):'.data'}
starts=sorted(points)
def key(a): return starts[bisect_right(starts,a)-1]
length={a:b-a for a,b in zip(starts,starts[1:]+[end])}
print('Parts',len(starts),'largest',sorted([(n,points[a]) for a,n in length.items()],reverse=True)[:10])
pin={key(symbols[n]) for n in ['_main','_utboot','_utleave','_utenter','_utenter_c','_utleave_c']}
pin.add(base)
for a,t,v in rel:
    if addr('.rodata')<=a<addr('.data'): pin.add(key(a))

# Keep all startup strings and tables used by the loader resident.
for a,t,v in rel:
    if key(a) in (base,key(symbols['_utboot'])) and addr('.rodata')<=v<addr('.data'):
        pin.add(key(v))
resident=bytearray()
code=[bytearray()]
flash=[bytearray()]
where={}
limit=20000
for a in starts:
    if re.match(r'^\.text\._(gfx_|rast_tiles|world_room_info|ut_at|frame_get|blk_get|tile_get|in_block|plat_push|plat_fill|spr_|rd16|rd32|font_|draw_glyph|glyph|text_width)',points[a]):
        pin.add(a)
hits=Counter(key(v) for a,t,v in rel if addr('.text')<=v<addr('.rodata'))
combat=r'^\.text\._(attack_draw|battle_draw|battle_update|bullets_|bullet_|soul_|attack_run|board_|box_|draw_box|draw_soul|draw_mon|draw_hud|rnd_|abs_i|clamp_i)'
budget=39100
walking=r'^\.text\._(world_update|world_draw|world_walkable|cell_walkable|player_free|player_move|step$|objs_update|touches|pl_walk_step|room_update|room_draw_|room_speed|room_ice|encounter_step|event_blocking|event_update|text_active|world_camera|obj_sprite|obj_at|boxes_meet|game_frame|game_draw|ut_row|room_at|flag_get|play_ut|pl_sliding|on_floor_obj|ut_read|ut_ptr)'
for a in sorted(starts,key=length.get):
    if re.match(walking,points[a]) and a not in pin and length[a]<=budget-26900:
        pin.add(a)
        budget-=length[a]
    if re.match(walking,points[a]): print('Walk',points[a],length[a],a in pin)

for a in sorted(starts,key=length.get):
    if re.match(combat,points[a]) and a not in pin and length[a]<=budget-10300:
        pin.add(a)
        budget-=length[a]
    if re.match(combat,points[a]): print('Fight',points[a],length[a],a in pin)
for a in sorted(hits,key=lambda a: -(hits[a]+(300 if re.match(r'^\.text\._(blend|frame_row|rast_|index332|px_at|add$|shake_of|writer_|set_pixel|sprite_item|plat_|game_frame|play_ut|game_draw|menu_input|ut_|blk_|eadk_|lzma_|LzmaDec_DecodeReal2)',points[a]) else 0))/length[a]):
    if a not in pin and points[a].startswith('.text._') and length[a]<=budget:
        pin.add(a)
        budget-=length[a]
print('Hot',sum(length[a] for a in pin if points[a].startswith('.text')))

# Keep normal code transfers short. Never split a single function.
# Choose the smallest target that stays within the loader's page table.
def paged(a):
    return points[a].startswith('.text._') and a not in pin and not points[a].startswith('.text.__')
def page_count(sizes,cap):
    count, used=1,0
    for n in sizes:
        if used and used+n>cap:
            count+=1
            used=0
        used+=n
    return count
sizes=[length[a] for a in starts if paged(a)]
static_pages=page_count([length[a] for a in starts if points[a].startswith('.rodata.') and a not in pin],60000)
cap=next(c for c in range(9500,20001,500) if page_count(sizes,c)+static_pages+1<=36)
# The build no longer swaps in a 20K LZMA decoder.
# Allocate only the biggest window a packed code bank can need.
limit=max(cap,max(sizes))
assert limit<=20000
print('Target code page',cap,'window',limit)
for a in starts:
    name=points[a]
    raw=image[a-base:a-base+length[a]]
    if name.startswith('.text._') and a not in pin and not name.startswith('.text.__'):
        if len(raw)>limit: raise ValueError(name)
        if code[-1] and len(code[-1])+len(raw)>cap: code.append(bytearray())
        where[a]=('code',len(code),len(code[-1]))
        code[-1]+=raw
    elif name.startswith('.rodata.') and a not in pin:
        if len(raw)>60000: raise ValueError(name)
        if len(flash[-1])+len(raw)>60000:flash.append(bytearray())
        where[a]=('flash',len(flash)+len(code),len(flash[-1]))
        flash[-1]+=raw
    else:
        where[a]=('resident',0,len(resident))
        resident+=raw
print('Layout',len(resident),list(map(len,code)),list(map(len,flash)),flush=True)
def resident_addr(a):
    k=key(a)
    assert where[k][1]==0
    return base+where[k][2]+a-k
frame=next(a for a in starts if points[a]=='.text._gfx_end')
Path('frame.addr').write_text(hex(resident_addr(frame)))
gate=resident_addr(symbols['_utenter'])
fix=[[] for _ in range(len(code)+1)]
stubs={}
window=base+len(resident)+3000
for a,t,v in rel:
    if t==3:
        print('short relocation',points[key(a)],hex(a),hex(v))
        continue
    if t!=5:
        raise ValueError(('Unhandled relocation',hex(a),t,points[key(a)]))
    if not base<=v<end:continue
    x,y=key(a),key(v)
    kind,num,off=where[x]
    assert kind!='flash'
    off+=a-x
    buf=code[num-1] if num else resident
    dest,bank,pos=where[y]
    pos+=v-y
    if dest=='resident':
        target=base+pos
    elif dest=='flash':
        target=(bank<<16)+pos
        assert off<16777216, (off,points[x])
        fix[num].append(off)
    elif v!=y or (bank==num and off and buf[off-1] in (0xcd,0xc3)):
        # Interior labels include switch jump-table entries.
        target=window+pos
    else:
        if v not in stubs:
            stubs[v]=base+len(resident)
            resident+=b'\xcd'+word(gate)+bytes([bank])+u16(pos)
        target=stubs[v]
    buf[off:off+3]=word(target)
print('Stubs',len(stubs),'fixups',list(map(len,fix)),flush=True)
assert len(resident)<=window-base
def table(seq):return u16(len(seq))+b''.join(map(word,seq))
chunks=[table(fix[0])]+[u16(len(c))+c+table(fix[i+1]) for i,c in enumerate(code)]+flash
assert len(chunks)<=36
m=resident_addr(symbols['_utmeta'])-base
assert resident[m:m+6]==b'UTbank'
manifest=word(window)+bytes([len(chunks)])+b''.join(u16(len(c)) for c in chunks)
resident[m:m+len(manifest)]=manifest
resident+=bytes(window-base+limit-len(resident))
print('Expanded',len(resident),'static',size('.bss'),'archive banks',sum(map(len,chunks)),flush=True)
assert len(resident)<150000 and size('.bss')<60690
for i,c in enumerate(chunks):
    c=b'UTCE'+bytes([i,1,0,0])+c
    name='UTBNK%02d'%i
    assert len(c)<=65000
    (out/(name+'.8xv')).write_bytes(appvar(name,c))
Path('bank.bin').write_bytes(resident)
subprocess.run(['convbin','-r','-e','zx7','-k','8xp-compressed','-u','-n','UNDERTAL','-j','bin','-i','bank.bin','-o','bin/UNDERTAL.8xp'],check=True)
program=out/'UNDERTAL.8xp'
print('Combined RAM',program.stat().st_size+len(resident))
assert program.stat().st_size+len(resident)<=150000
