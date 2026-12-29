#!/usr/bin/env python3
"""Build Data/parts.tsv, spellings of characters by their components.

Usage: python3 Tools/parts.py chaizi-jt.txt  (see Data/CHAIZI-NOTICE.txt)
"""
import collections, itertools, pathlib, sys

data = pathlib.Path(__file__).resolve().parent.parent/'Data'
readings = collections.defaultdict(list)
for line in (data/'hanzi.tsv').read_text().splitlines():
    if line and line[0] != '#':
        key, text, weight = line.split('\t')
        readings[text].append((int(weight), key))
# Radicals go by the names people know them under.
names = dict(亻='ren', 氵='shui', 扌='shou ti', 讠='yan', 訁='yan', 钅='jin', 釒='jin', 艹='cao', 宀='bao mian',
             纟='si', 糹='si', 饣='shi', 飠='shi', 忄='xin', 犭='quan', 辶='zou', 阝='fu er', 冫='bing', 刂='dao', 灬='huo',
             礻='shi', 衤='yi', 疒='bing', 囗='wei kou', 彳='chi ren', 攵='wen', 丶='dian', 丨='shu', 丿='pie',
             一='yi heng', 乚='zhe', 冖='mi', 勹='bao', 厂='chang', 广='guang', 罒='si', 覀='xi', 糸='si', 肀='yu',
             牜='niu', 王='wang', 玉='yu wang', 月='yue', 肉='rou', 竹='zhu', 虍='hu', 髟='biao', 隹='zhui')
def spell(part):
    if part in names: return names[part].split()
    # At most two readings, and only common ones beside the first.
    known = sorted(readings.get(part, []), reverse=True)
    return [k for i, (w, k) in enumerate(known[:2]) if not i or w >= known[0][0]*0.8]
rows = {}
for line in pathlib.Path(sys.argv[1]).read_text(encoding='utf8').splitlines():
    text, *ways = line.split('\t')
    if text not in readings: continue
    weight = max(w for w, _ in readings[text])
    for way in ways:
        parts = way.split()
        if not 2 <= len(parts) <= 5: continue
        choices = [spell(p) for p in parts]
        if all(choices):
            for key in itertools.islice(itertools.product(*choices), 8): rows["'".join(key), text] = weight
with (data/'parts.tsv').open('w') as out:
    out.write('# Derived from chaizi. See CHAIZI-NOTICE.txt.\n')
    for (key, text), weight in sorted(rows.items(), key=lambda r: (r[0][0], -r[1], r[0][1])):
        out.write(f'{key}\t{text}\t{weight}\n')
print(len(rows), 'spellings of', len({t for _, t in rows}), 'characters')
