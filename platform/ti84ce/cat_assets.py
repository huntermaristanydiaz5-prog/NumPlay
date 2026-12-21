"""Run only in the temporary CI checkout, before make."""
from pathlib import Path
import re, subprocess
root = Path("games/catninja")
src = root / "src"
data, header, main = [(src / f).read_text() for f in ("data.c","data.h","main.c")]
blob = bytearray(b"CN01")
for name in ("cn_tiles","cn_sprite_px","cn_map_z"):
    match = re.search(r"const uint8_t "+name+r"\[(\d+)\] = \{([^}]+)\};", data)
    size = int(match[1])
    payload = bytes(int(x,0) for x in match[2].split(",") if x.strip())
    assert len(payload) == size
    decl = f"extern const uint8_t {name}[{size}];"
    assert header.count(decl) == 1
    header = header.replace(decl, f"extern const uint8_t *{name};")
    data = data.replace(match[0], f"const uint8_t *{name};")
    if len(blob)==4:
        init = ""
    init += f"  {name} = base + {len(blob)};\n"
    blob.extend(payload)
assert len(blob)==48477
entry = "int main(void) {"
assert main.count(entry)==1
main = main.replace(entry, '''#include <fileioc.h>
#include <string.h>
#include "data.h"
int main(void) {
  uint8_t h = ti_Open("CNASSET","r");
  if (!h) return 1;
  const uint8_t *base = ti_IsArchived(h) && ti_GetSize(h)==48477 ? ti_GetDataPtr(h) : NULL;
  ti_Close(h);
  if (!base || memcmp(base,"CN01",4)) return 1;
''' + init)
out = root / "build/ti84ce/catninja/bin"
out.mkdir(parents=True,exist_ok=True)
raw = out / "CNASSET.bin"
raw.write_bytes(blob)
subprocess.run(["convbin","-j","bin","-k","8xv","-r","-n","CNASSET","-i",str(raw),"-o",str(raw.with_suffix(".8xv"))],check=True)
for name, text in zip(("data.c","data.h","main.c"),(data,header,main)):
    (src/name).write_text(text)
