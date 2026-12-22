"""Prepare a disposable FNAF2 source checkout for CEdev."""
from pathlib import Path
import struct, subprocess
src=Path('games/fnaf2/src')
data=(src/'data.bin').read_bytes()
assert data[:8]==b'FNF2\x08\0\0\0'
offsets=list(struct.unpack_from('<8I',data,8))+[len(data)]
sections=[bytearray(data[a:b]) for a,b in zip(offsets,offsets[1:])]
pics,table,bank=sections[2:5]
pages=[bytearray()]
def add(blob):
    assert len(blob)<=60000
    if len(pages[-1])+len(blob)>60000:
        pages.append(bytearray())
    loc=((len(pages)-1)<<16)|len(pages[-1])
    pages[-1].extend(blob)
    return loc
records={}
starts=set()
for i in range(0,len(pics),12):
    w,h,q,_,base,count,pos=struct.unpack_from('<4BHHI',pics,i)
    step=3 if base==65535 else 5
    length=step*(w*h if step==3 else count)
    assert pos+length<=len(table)
    records[i]=(pos,length)
    for j in range(pos+step-3,pos+length,step):
        starts.add(j)
where={j:int.from_bytes(table[j:j+3],'little') for j in starts}
cuts=sorted(set(where.values()))+[len(bank)]
locations={}
for a,b in zip(cuts,cuts[1:]):
    assert a<b
    # Huffman lookahead can read four additional bytes.
    if len(pages[-1])+b-a+4>60000:
        pages[-1].extend(bytes(4))
        pages.append(bytearray())
    assert b-a<=59996
    locations[a]=add(bank[a:b])
pages[-1].extend(bytes(4))
for j,k in where.items():
    table[j:j+3]=locations[k].to_bytes(3,'little')
for i,(pos,n) in records.items():
    struct.pack_into('<I',pics,i+8,add(table[pos:pos+n]))
refs=[add(s) if i not in (3,4) else 0 for i,s in enumerate(sections)]
assert len(pages)<100
out=src.parent/'build/ti84ce/fnaf2/bin'
out.mkdir(parents=True,exist_ok=True)
for i,page in enumerate(pages):
    name=f'F2P{i:02}'
    raw=out/(name+'.bin')
    raw.write_bytes(page)
    subprocess.run(['convbin','-j','bin','-k','8xv','-r','-n',name,'-i',str(raw),'-o',str(raw.with_suffix('.8xv'))],check=True)
print(len(pages),'pages, bytes:',sum(map(len,pages)))
def patch(file,pairs):
    p=src/file
    s=p.read_text()
    for a,b in pairs:
        assert a in s,a
        s=s.replace(a,b)
    p.write_text(s)
patch('res.h',[('p[2] << 16','(uint32_t)p[2] << 16'),
('static inline const uint8_t *section(int s) { return fnaf2_bin + rd32(fnaf2_bin + 8 + 4 * s); }',
'''extern const uint8_t *f2_pages[];
static inline const uint8_t *resolve_page(uint32_t loc) {
    return f2_pages[loc>>16]+(loc&65535);
}
static inline const uint8_t *section(int s) {
    static const uint32_t refs[]={'''+','.join(str(x)+'UL' for x in refs)+'''};
    return resolve_page(refs[s]);
}''')])
patch('main.c',[('extern const uint8_t fnaf2_data[];', '''#include <fileioc.h>
static const uint16_t sizes[]={'''+','.join(str(len(p)) for p in pages)+'''};
const uint8_t *f2_pages[sizeof sizes/sizeof sizes[0]];'''),
('  uint16_t band[','''  for(unsigned i=0;i<sizeof sizes/sizeof sizes[0];i++){
    char name[]="F2P00";
    name[3]+=(i/10);
    name[4]+=(i%10);
    uint8_t h=ti_Open(name,"r");
    if(!h) return 1;
    if(ti_IsArchived(h) && ti_GetSize(h)==sizes[i]) f2_pages[i]=ti_GetDataPtr(h);
    ti_Close(h);
    if(!f2_pages[i]) return 1;
  }
  static uint16_t band['''),('fnaf2_bin = fnaf2_data;', 'fnaf2_bin = f2_pages[0];')])
patch('pic.c',[(', *t = section(SEC_TABLE)',''),
('t + rd32(p + 8)','resolve_page(rd32(p + 8))'),
('t + rd32(section(SEC_PICS) + 12 * base + 8)','resolve_page(rd32(section(SEC_PICS) + 12 * base + 8))'),
('const uint8_t *bank = section(SEC_BANK);',''),
('bank + square_at(&in, my * in.mw + mx)','resolve_page(square_at(&in, my * in.mw + mx))')])
