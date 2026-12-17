import re, sys, glob, os
# uso: NL4S_MD=percorso/di/nlconvert/doc/nl4s.md python3 tools/nl4_fields.py > Source/Nl4Fields.inc
import os as _os
md = open(_os.environ.get('NL4S_MD', 'nlconvert/doc/nl4s.md')).read()
fields = {}   # name -> list of (bitpos)
order = []
prev = {}
for line in md.splitlines():
    m = re.match(r'(0x[0-9a-f]+)\s*\|\s*1\s*\|\s*`([^`]+)`\s*\|\s*(.*)', line)
    if not m: continue
    off = int(m.group(1), 16); pat = m.group(2).replace(' ', ''); desc = m.group(3)
    cur = {}
    for part in desc.split(';'):
        mm = re.match(r'\s*([a-z])=([^ (\[]+)', part)
        if mm:
            cur[mm.group(1)] = prev.get(mm.group(1)) if mm.group(2) == '^' else mm.group(2)
    for i, ch in enumerate(pat):
        if ch in cur and cur[ch]:
            n = cur[ch]
            if n not in fields: fields[n] = []; order.append(n)
            fields[n].append(off * 8 + i)
    prev = cur
def decode(d, base=0):
    out = {}
    for n in order:
        v = 0
        for b in fields[n]:
            bit = base * 8 + b
            v = (v << 1) | ((d[bit // 8] >> (7 - bit % 8)) & 1)
        out[n] = v
    return out
def _unused():
    print({n: len(fields[n]) for n in order})
    for f in sorted(glob.glob(sys.argv[1]))[:int(sys.argv[2]) if len(sys.argv) > 2 else 5]:
        d = open(f, 'rb').read()
        print(os.path.basename(f), decode(d))

if __name__ == '__main__':
    print("// Campi dei file .nl4s (Nord Lead 4), generati da doc/nl4s.md di github.com/daneos/nlconvert.")
    print("struct Nl4Field { const char* name; int count; int bits[8]; };")
    print("static const Nl4Field nl4Fields[] = {")
    for n in order:
        print('    { "%s", %d, { %s } },' % (n, len(fields[n]), ', '.join(str(x) for x in fields[n])))
    print("};")
