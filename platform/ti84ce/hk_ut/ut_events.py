"""Lower NumPlay event continuations in a disposable CE build tree only."""
import re
from pathlib import Path
import sys

src = Path(sys.argv[1])
header = src / 'event.h'
h = header.read_text()
assert 'goto *c->at' in h
h = h.replace('void *at;', 'unsigned at;')
h = h.replace('do { if (c->at) goto *c->at; } while (0); {','switch (c->at) { case 0:;')
h = h.replace('c->at = &&EV_CAT(ev_at_, n); EV_CAT(ev_at_, n):','c->at = (n)+1; case (n)+1:')
assert '&&EV_CAT' not in h
header.write_text(h)

# An inner switch would capture the continuation cases. Dispatch to ordinary
# labels first so that the resume path skips the original expression.
count = 0
def lower(m):
    global count
    body = m.group()
    for hit in reversed(list(re.finditer(r'switch\s*\([^\n]*?\)\s*\{',body))):
        start,end = hit.span()
        depth = 1
        stop = end
        while depth:
            depth += (body[stop]=='{') - (body[stop]=='}')
            stop += 1
        code = body[end:stop-1]
        assert not re.search(r'\b(for|while|switch|do)\s*[(\{]',code)
        count += 1
        prefix = 'ut_branch_%d_' % count
        dispatch = [hit.group()]
        def label(match):
            dest = prefix + (match[1] or 'default')
            dispatch.append(match.group()+' goto '+dest+';')
            return dest+':;'
        code = re.sub(r'\b(?:case\s+(\w+)|default):',label,code)
        code = code.replace('break;', 'goto '+prefix+'end;').replace('EV_FALL;', ';')
        dispatch.append('} goto '+prefix+'end;')
        body = body[:start]+'\n'.join(dispatch)+code+prefix+'end:;'+body[stop:]
    return body

for path in src.glob('*.c'):
    old = path.read_text()
    new = re.sub(r'\bEV_BEGIN\b.*?\bEV_END\b',lower,old,flags=re.S)
    new = new.replace('c->at = NULL','c->at = 0')
    if new!=old:
        path.write_text(new)
if count!=10:
    raise ValueError('Review changed event switches: %d'%count)
print('Prepared numeric event continuations and',count,'nested switches')
