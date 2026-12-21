from pathlib import Path
from tempfile import TemporaryDirectory
from pack_ce import build, extract
import sys

for src in map(Path,sys.argv[1:]):
    raw = src.read_bytes()
    prefix,data = extract(raw)
    assert data == raw
    assert extract(b'wrapper'+data+b'trailer') == (prefix,data)
    try:
        extract(data[:-1])
    except ValueError:
        pass
    else:
        raise AssertionError('accepted truncated file')
    with TemporaryDirectory() as tmp:
        out = Path(tmp)
        build(src,out)
        restored = bytearray()
        for i,file in enumerate(sorted(out.glob('*.8xv'))):
            d = file.read_bytes()
            word = lambda p: int.from_bytes(d[p:p+2],'little')
            assert d[:11]==b'**TI83F*\x1a\x0a\x00'
            assert word(53)==len(d)-57 and word(55)==13
            assert word(57)==word(70)==len(d)-74
            assert d[59]==21 and d[69]==128 and word(72)==len(d)-76
            assert d[60:68].rstrip(b'\0').decode()==prefix+'DAT%02d'%i
            assert word(len(d)-2)==sum(d[55:-2])%65536
            restored.extend(d[74:-2])
        assert restored==data
        print('Verified',src)
