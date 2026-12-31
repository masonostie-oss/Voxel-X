"""Makes core/island_data.h (every block of the tutorial island, its signs, chests and creatures) and app/hints_data.h (every
sign and page) from island.py and words.py. Run: python3 tools/island/pack.py (needs numpy; takes a minute or two).
World x and z are the script's X and Z less 48. SPDX-License-Identifier: MIT"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..', '..')
sys.path.insert(0, HERE)
import numpy as np, island as I, words as W

def pack(d):
    """bytes: 0..127 = that many + 1 letters follow; 128 + n = copy n + 3 from 'back', one byte below 128 or two"""
    n = len(d); big = 1 << 30; cost = [big] * n + [0]; how = [None] * n; seen = {}; best = [(0, 0)] * n
    for i in range(n - 2):
        k = d[i:i + 3]; bl = bo = 0
        for j in reversed(seen.get(k, ())[-64:]):
            l = 3
            while i + l < n and l < 130 and d[j + l] == d[i + l]: l += 1
            if l > bl: bl, bo = l, i - j
            if l == 130: break
        best[i] = (bl, bo); seen.setdefault(k, []).append(i)
    for i in range(n - 1, -1, -1):
        l, o = best[i]
        for m in sorted({l, l // 2 + 2, 3}):
            if 3 <= m <= l and (2 if o < 128 else 3) + cost[i + m] < cost[i]: cost[i] = (2 if o < 128 else 3) + cost[i + m]; how[i] = (0, m, o)
        for m in range(1, min(33, n - i + 1)):
            if 1 + m + cost[i + m] < cost[i]: cost[i] = 1 + m + cost[i + m]; how[i] = (1, m, 0)
    out = bytearray(); i = 0
    while i < n:
        lit, m, o = how[i]
        if lit: out.append(m - 1); out += d[i:i + m]
        else: out.append(128 + m - 3); out += bytes([o]) if o < 128 else bytes([128 | o >> 8, o & 255])
        i += m
    return bytes(out)

def rows(b, per=32): return ',\n    '.join(','.join(str(v) for v in b[i:i + per]) for i in range(0, len(b), per))
q = lambda s: '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'

# ---- the signs' words, by number: three to a stop (what to do, if stuck, when done), then the others
SAY = []; NUM = {}
for s in W.STOPS: NUM[s[0]] = len(SAY); SAY += list(s[3:6])
for k, _, t in W.OTHER: NUM[k] = len(SAY); SAY.append(t)

# ---- the land and the building, one column of 16 x 16 x 48 at a time, each upright row after the last
assert len(I.PAL) <= 256
off = [0]; data = b''
for cz in range(7):
    for cx in range(7):
        b = I.V[:, cz * 16:cz * 16 + 16, cx * 16:cx * 16 + 16].transpose(1, 2, 0).reshape(-1).astype(np.uint8).tobytes()
        data += pack(b); off.append(len(data))
CH = ['Hall', 'Bench', 'Forge', 'Shed', 'Mobility', 'Cat', 'Painting', 'Pond', 'Campfire']
chests = [(x, y, z, CH.index(n)) for x, y, z, _, n in I.chests] + [(59, 77, 85, CH.index('Campfire'))]
KIND = {'pig': 'MOB_PIG', 'cow': 'MOB_COW', 'sheep': 'MOB_SHEEP', 'chicken': 'MOB_CHICKEN', 'storage': 'MOB_MINECART'}
mobs = []
for k, x, z in I.mobs:
    y = I.ground(x, z) + 1 if k != 'storage' else int(I.H[z, x]) + 1
    mobs.append((KIND[k], x, y, z))
mobs += [('MOB_MINECART', 73, 82, 64), ('MOB_BOAT', 106, 76, 59)]
with open(os.path.join(ROOT, 'core', 'island_data.h'), 'w') as f:
    f.write('/* Made by tools/island/pack.py: change tools/island/island.py, not this. SPDX-License-Identifier: MIT */\n')
    f.write('#define ISLE_PAL_N %d\n#define ISLE_Y0 %d\n#define ISLE_YN %d\n' % (len(I.PAL), I.Y0, I.YN))
    f.write('static const char *const ISLE_PAL[ISLE_PAL_N] = {\n    ' + ',\n    '.join(q(p) for p in I.PAL) + ' };\n')
    f.write('static const uint16_t ISLE_AT[50] = { ' + ','.join(map(str, off)) + ' };\n')
    f.write('static const uint8_t ISLE_DATA[%d] = {\n    %s };\n' % (len(data), rows(data)))
    f.write('/* x and z as in the script, y the game\'s: what a sign says (hints_data.h) */\n')
    f.write('static const uint8_t ISLE_SIGN[][4] = { ' + ', '.join('{ %d,%d,%d, %d }' % (x, y, z, NUM[k]) for x, y, z, _, k in I.signs) + ' };\n')
    f.write('enum { ' + ', '.join('ISLE_CH_' + c.upper() for c in CH) + ' };\n')
    f.write('static const uint8_t ISLE_CHEST[][4] = { ' + ', '.join('{ %d,%d,%d, %d }' % c for c in chests) + ' };\n')
    f.write('static const uint8_t ISLE_FURNACE[][4] = { ' + ', '.join('{ %d,%d,%d, 0 }' % c for c in I.furnaces) + ' };\n')
    f.write('static const uint8_t ISLE_MOB[][4] = { ' + ', '.join('{ %s, %d,%d,%d }' % m for m in mobs) + ' };\n')
    f.write('enum { ' + ', '.join('ISLE_SAY_%s = %d' % (k.upper(), NUM[k]) for k, _, _ in W.OTHER) + ' };\n')
    f.write('/* where each stop is, for the list\'s light; the last is the big doors */\n')
    f.write('static const uint8_t ISLE_STOP[%d][3] = { ' % (len(I.STOPS) + 1) + ', '.join('{ %d,%d,%d }' % (x, y, z) for _, x, z, y, _ in I.STOPS) + ', { %d,%d,%d } };\n' % (I.CX, I.F + 1, I.CZ - 9))
    f.write('#define ISLE_BUTTON_X %d\n#define ISLE_BUTTON_Y %d\n#define ISLE_BUTTON_Z %d\n' % I.BUTTON)
    f.write('#define ISLE_CAGE_X %d\n#define ISLE_CAGE_Y %d\n#define ISLE_CAGE_Z %d\n' % I.CELL)
    f.write('#define ISLE_START_X %d\n#define ISLE_START_Y %d\n#define ISLE_START_Z %d\n' % (I.CX, I.F, I.CZ + 2))

# ---- the pages
SHORT = ['Buttons', 'First day', 'Crafting', 'Tools', 'Farming', 'Mining', 'Nights', 'If you die', 'Health', 'Travel']
ICON = ['oak_sign', 'wooden_pickaxe', 'crafting_table', 'copper_saw', 'wheat', 'iron_ore', 'bed', 'grave', 'apple', 'boat']
FIX = {'STUB': 'copper_pickaxe', 'BED': 'bed', 'GRAVE': 'grave', 'FEATHER': 'feather', '': 'oak_sign'}
def val(t):
    for k, v in W.VAL.items(): t = t.replace('{%s}' % k, v)
    return t
with open(os.path.join(ROOT, 'app', 'hints_data.h'), 'w') as f:
    f.write('/* Made by tools/island/pack.py: change tools/island/words.py, not this. SPDX-License-Identifier: MIT */\n')
    f.write('typedef struct { const char *title, *pic, *line[3]; } HintPage;\n')
    f.write('#define HINT_TOPICS %d\n#define HINT_SAY_N %d\n' % (len(SHORT), len(SAY)))
    f.write('static const char *const HINT_SHORT[HINT_TOPICS] = { %s };\n' % ', '.join(map(q, SHORT)))
    f.write('static const char *const HINT_NAME[HINT_TOPICS] = { %s };\n' % ', '.join(q(p[0]) for p in W.PAGES[:10]))
    f.write('static const char *const HINT_ICON[HINT_TOPICS] = { %s };\n' % ', '.join(map(q, ICON)))
    f.write('static const uint8_t HINT_FROM[HINT_TOPICS + 1] = { ')
    n = 0; at = []
    for _, ps in W.PAGES[:10]: at.append(n); n += len(ps)
    f.write(', '.join(map(str, at + [n])) + ' };\n')
    f.write('static const HintPage HINT_PAGE[%d] = {\n' % n)
    for _, ps in W.PAGES[:10]:
        for p in ps: f.write('    { %s, %s, { %s } },\n' % (q(p[0]), q(FIX.get(p[1], p[1])), ', '.join(q(val(x)) for x in p[2:5])))
    f.write('};\n/* the signs, three to a stop (what to do, if stuck, when done), then the others; | starts a new line */\n')
    f.write('static const char *const HINT_SAY[HINT_SAY_N] = {\n    ' + ',\n    '.join(q(t) for t in SAY) + ' };\n')
print('palette', len(I.PAL), 'packed', len(data), 'signs', len(I.signs), 'chests', len(chests), 'mobs', len(mobs), 'pages', n)
