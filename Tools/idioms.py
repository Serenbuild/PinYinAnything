#!/usr/bin/env python3
"""Build Data/idioms.tsv from the word list of jieba (MIT licence).

Usage: python3 Tools/idioms.py dict.txt.big-or-dict.txt
The list has no pinyin. A reading is used only when it is certain: the
character has one reading, or nearly every phrase in Data/lexicon.tsv agrees.
"""
import collections, math, pathlib, sys

data = pathlib.Path(__file__).resolve().parent.parent/'Data'
def rows(name):
    for line in (data/f'{name}.tsv').read_text().splitlines():
        if line and line[0] != '#': yield line.split('\t')

readings = collections.defaultdict(set)
for key, text, _ in rows('hanzi'): readings[text].add(key)
seen = collections.defaultdict(collections.Counter)
own = set()
for name in ('words', 'technical', 'everyday', 'lexicon'):
    for key, text, weight in rows(name):
        own.add(text)
        if name == 'lexicon':
            for syllable, character in zip(key.split("'"), text): seen[character][syllable] += 1
def certain(character):
    if len(readings[character]) == 1: return next(iter(readings[character]))
    common = seen[character].most_common(1)
    if not common: return None
    syllable, count = common[0]
    total = sum(seen[character].values())
    return syllable if total >= 5 and count >= total*0.97 and syllable in readings[character] else None

out, unsure = [], 0
for line in pathlib.Path(sys.argv[1]).read_text(encoding='utf8').splitlines():
    text, frequency, *tag = line.split()
    if tag != ['i'] or len(text) != 4 or text in own or int(frequency) < 3: continue
    key = [certain(c) for c in text]
    if None in key: unsure += 1; continue
    # Below everyday words, so idioms never replace what is typed more often.
    out.append((min(95, round(40+20*math.log10(int(frequency)))), "'".join(key), text))
out.sort(key=lambda r: (-r[0], r[1], r[2]))
with (data/'idioms.tsv').open('w') as file:
    file.write('# Derived from jieba. See JIEBA-LICENSE.txt.\n')
    for weight, key, text in out: file.write(f'{key}\t{text}\t{weight}\n')
print(len(out), 'idioms,', unsure, 'skipped for uncertain pinyin')
