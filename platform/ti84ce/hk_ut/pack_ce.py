"""Extract a supported NumPlay data.bin or NWA into archived TI CE AppVars."""
from pathlib import Path
from struct import pack, unpack_from
from sys import argv

PAGE = 60000

def extract(raw):
    for magic, prefix, stride in [(b'UTD1','UT',4),(b'HKNW','HK',8)]:
        pos = -1
        while True:
            pos = raw.find(magic, pos+1)
            if pos < 0:
                break
            d = memoryview(raw)[pos:]
            u = lambda p: unpack_from('<I', d, p)[0]
            if len(d)<8 or not 1<=u(4)<=64:
                continue
            n = u(4)
            base = 8+n*stride
            if len(d)<base or u(8)!=base:
                continue
            offsets = [u(8+i*stride) for i in range(n)]
            if sorted(offsets)!=offsets or offsets[-1]>len(d):
                continue
            if prefix=='UT':
                if n!=11 or offsets[3]+4>len(d):
                    continue
                end = offsets[-1]+8*u(offsets[3])
            else:
                ends = [p+u(12+i*8) for i,p in enumerate(offsets)]
                if any(a>b for a,b in zip(ends,offsets[1:])):
                    continue
                end = ends[-1]
            if end<=len(d):
                return prefix,bytes(d[:end])
    raise ValueError('No complete supported NumPlay data table')

def appvar(name, payload):
    size = len(payload)
    record = pack('<HHB8sBBHH',13,size+2,0x15,name.encode(),0,128,size+2,size)+payload
    return (b'**TI83F*\x1a\x0a\x00'+bytes(42)+pack('<H',len(record))+
            record+pack('<H',sum(record)&65535))

def build(src, out):
    prefix,data = extract(src.read_bytes())
    count = (len(data)+PAGE-1)//PAGE
    if count>99:
        raise ValueError('Archive too large')
    out.mkdir(exist_ok=True,parents=True)
    for i in range(count):
        name = prefix+'DAT%02d'%i
        block = data[i*PAGE:(i+1)*PAGE]
        (out/(name+'.8xv')).write_bytes(appvar(name,block))
    print(prefix,len(data),'bytes in',count,'AppVars')
    return len(data)

if __name__=='__main__':
    build(Path(argv[1]),Path(argv[2]))
