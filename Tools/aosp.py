"""Build Data/lexicon.tsv and Data/frequency.tsv from the word list of the Android Open Source Project.

Usage: python3 Tools/aosp.py rawdict_utf16_65105_freq.txt
Source: platform/packages/inputmethods/PinyinIME, jni/data (Apache License 2.0).
Only maintainers run this. The keyboard never downloads anything.
"""
from pathlib import Path
import collections, hashlib, math, sys

raw = Path(sys.argv[1]).read_bytes()
blob = hashlib.sha1(b'blob %d\0' % len(raw) + raw).hexdigest()
if blob != '28805ba68eb8df265c1d227fb99e841ff3302aef':
    raise SystemExit('Unexpected word list')
data = Path(__file__).resolve().parent.parent/'Data'
readings = collections.defaultdict(set)
bundled = set()
for line in (data/'hanzi.tsv').read_text().splitlines():
    if line and line[0] != '#':
        key, text, _ = line.split('\t')
        readings[text].add(key)
        bundled.add((key, text))
own = set()
hand = collections.defaultdict(int)
# Far more common than the hand-written homophone, so these go first.
lead = set("""作为 具有 网上 形成 机器 制度 打算 举行 经典 逐渐 等级 专辑 千万 出版 皇帝 即便 自行 搞得
编制 办事 没想 肌肉 未经 有意 压抑 享有 收回 交代 巨头 充实 试图""".split())
# Forum boilerplate in the source, not words anyone types.
drop = {'回复日期'}
for name in ['words', 'technical', 'everyday']:
    for line in (data/(name+'.tsv')).read_text().splitlines():
        if line and line[0] != '#':
            key, text, weight = line.split('\t')
            own.add(text)
            bundled.add((key, text))
            key = key.replace("'", '')
            hand[key] = max(hand[key], int(weight))

def fix(syllable, character):
    # The source writes ü as u after l and n, and reads 那 as nei in phrases.
    if character == '那' and syllable == 'nei': return 'na'
    if syllable in ('lue', 'nue'): return syllable[0]+'ve'
    return syllable

def score(frequency): return round(10+25*math.log10(max(1.0, float(frequency))))

rows, known, skipped = {}, {}, 0
for line in raw.decode('utf-16').splitlines():
    fields = line.split()
    if len(fields) < 4: continue
    text, frequency, traditional, *syllables = fields
    syllables = [fix(s, c) for s, c in zip(syllables, text)]
    # Measured frequencies for what the project already lists itself.
    if (entry := ("'".join(syllables), text)) in bundled and score(frequency) > 20:
        known[entry] = max(score(frequency), known.get(entry, 0))
    if len(text) < 2 or traditional != '0' or text in own or text in drop: continue
    if len(syllables) != len(text) or any(s not in readings[c] for s, c in zip(syllables, text)):
        skipped += 1
        continue
    # Hand-written entries weigh 110 to 160 and normally stay in front.
    weight = max(20, min(134, score(frequency)))
    key = "'".join(syllables)
    if hand[key.replace("'", '')]: weight = min(weight, hand[key.replace("'", '')]-1)
    if text in lead: weight = max(weight, hand[key.replace("'", '')]+1)
    rows[key, text] = max(weight, rows.get((key, text), 0))
with (data/'lexicon.tsv').open('w') as out:
    out.write('# Derived from the Android Open Source Project. See AOSP-NOTICE.txt.\n')
    for (key, text), weight in sorted(rows.items(), key=lambda r: (-r[1], r[0])):
        out.write(f'{key}\t{text}\t{weight}\n')
with (data/'frequency.tsv').open('w') as out:
    out.write('# Derived from the Android Open Source Project. See AOSP-NOTICE.txt.\n')
    for (key, text), value in sorted(known.items()):
        out.write(f'{key}\t{text}\t{value}\n')
print(len(rows), 'phrases,', skipped, 'skipped')
