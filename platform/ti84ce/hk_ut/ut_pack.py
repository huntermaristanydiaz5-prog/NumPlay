"""Pack whole Undertale records so the CE can use direct archive pointers."""
from pathlib import Path
from struct import unpack_from
from sys import argv
from pack_ce import appvar,extract

def build(src,out):
    tag,d = extract(src.read_bytes())
    if tag!='UT':
        raise ValueError('Expected UTD1')
    u=lambda i:unpack_from('<I',d,i)[0]
    sec=[u(8+4*i) for i in range(11)]
    rooms=sec[3]
    blocks=sec[9]
    if u(rooms)!=185 or u(blocks)>4096:
        raise ValueError('Unexpected game version')
    cuts={0,sec[4],sec[5],sec[6],blocks,sec[10],len(d)}
    for i in range(u(rooms)):
        for j in (4,5):
            pos=sec[j]+u(rooms+4+32*i+16+4*(j-4))
            if not sec[j]<=pos<=sec[j+1]:
                raise ValueError('Invalid room offset')
            cuts.add(pos)
    for i in range(u(blocks)):
        pos=blocks+u(blocks+12+8*i)
        if not blocks+12+8*u(blocks)<=pos<sec[10]:
            raise ValueError('Invalid compressed block offset')
        cuts.add(pos)
    pages=[0]
    last=0
    for end in sorted(cuts):
        if end-last>60000:
            raise ValueError('Record too large')
        if end-pages[-1]>60000:
            pages.append(last)
        last=end
    pages.append(len(d))
    out.mkdir(exist_ok=True,parents=True)
    data=out/'bin'
    data.mkdir(exist_ok=True)
    restored=bytearray()
    for i,(a,b) in enumerate(zip(pages,pages[1:])):
        name='UTREC%02d'%i
        path=data/(name+'.8xv')
        path.write_bytes(appvar(name,d[a:b]))
        raw=path.read_bytes()
        if sum(raw[55:-2])%65536!=int.from_bytes(raw[-2:],'little'):
            raise ValueError('Checksum mismatch')
        restored.extend(raw[74:-2])
    if restored!=d or len(pages)>100:
        raise ValueError('Archive verification failed')
    (out/'ut_offsets.h').write_text('#define UT_PAGES %d\nstatic const uint32_t starts[] = {%s};\n'%
        (len(pages)-1,','.join(str(p)+'UL' for p in pages)))
    print(len(pages)-1,'AppVars verified;',u(rooms),'rooms;',u(blocks),'blocks')

if __name__=='__main__':
    build(Path(argv[1]),Path(argv[2]))
