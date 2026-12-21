"""Repack complete original records into archived CE AppVars, without changing their bytes."""
import pathlib, struct, subprocess, sys
src, out = map(pathlib.Path, sys.argv[1:3])
data = src.read_bytes()
def u32(p): return struct.unpack_from("<I", data, p)[0]
assert data[:4] == b"ISA1" and u32(4) == 5
starts = [u32(8+4*i) for i in range(5)] + [len(data)]
chunks = [bytearray()]
def add(record):
    assert 0 < len(record) <= 60000, len(record)
    if len(chunks[-1])+len(record)>60000: chunks.append(bytearray())
    assert len(chunks)<=32
    loc = ((len(chunks)-1)<<16)|len(chunks[-1])
    chunks[-1].extend(record)
    return loc
tables=[]
for s in range(5):
    start,end=starts[s:s+2]
    n=u32(start)
    if s in (0,2,3):
        offsets=[start+u32(start+4+4*i) for i in range(n)]+[end]
        records=[data[a:b] for a,b in zip(offsets,offsets[1:])]
    else:
        stride=4 if s==1 else 95
        assert start+4+n*stride<=end
        records=[data[start+4+i*stride:start+4+(i+1)*stride] for i in range(n)]
    tables.append([add(r) for r in records])
index=bytearray(b"ISC1"+struct.pack("<I",len(chunks)))
offset=48
for t in tables:
    index.extend(struct.pack("<II",len(t),offset))
    offset+=4*len(t)
for records in tables:
    for loc in records:
        assert (loc>>16)<len(chunks) and (loc&65535)<len(chunks[loc>>16])
for t in tables:
    for loc in t: index.extend(struct.pack("<I",loc))
assert len(index)<=60000
out.mkdir(parents=True,exist_ok=True)
for name,blob in [("ISINDEX",index)]+[(f"ISD{i:02d}",b) for i,b in enumerate(chunks)]:
    raw=out/(name+".bin")
    raw.write_bytes(blob)
    subprocess.run(["convbin","-j","bin","-k","8xv","-r","-n",name,"-i",str(raw),"-o",str(out/(name+".8xv"))],check=True)
    raw.unlink()
print("Packed",len(chunks),"asset chunks;",len(data),"original bytes")
