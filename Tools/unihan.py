"""Offline maintenance only. python3 Tools/unihan.py Unihan_Readings.txt[.bz2] Unihan_Variants.txt[.bz2]"""
import bz2, math, re, sys, unicodedata
from pathlib import Path
from collections import defaultdict
def simple(s):
    s = unicodedata.normalize("NFD", s.lower()).replace('u\u0308','v')
    return ''.join(c for c in s if 'a' <= c <= 'z')
scores = defaultdict(dict)
def learn(c, p, n):
    p = simple(p)
    if p and p not in ('r','m','n','ng','hm','hng'):
        scores[c][p] = max(scores[c].get(p,0),n)
src = sys.argv[1]
with (bz2.open if src.endswith('.bz2') else open)(src,'rt',encoding='utf8') as f:
    for line in f:
        if not line.startswith('U+'): continue
        code, field, value = line.strip().split('\t',2)
        c = chr(int(code[2:],16))
        if not 0x4e00 <= ord(c) <= 0x9fff: continue
        if field == 'kMandarin':
            learn(c,value.split()[0],2)
        if field == 'kTGHZ2013':
            for group in value.split():
                for reading in group.split(':')[-1].split(','):
                    learn(c,reading,9)
        if field == 'kHanyuPinlu':
            for reading,n in re.findall(r'([^\s(]+)\((\d+)\)',value):
                learn(c,reading,15 + int(3*math.log2(int(n)+1)))
for p,chars in dict(ni='你拟泥逆妮',ne='呢',hao='好号浩豪毫',wo='我握窝',de='的得地',
    ta='他她它',shi='是时事式市十使世试师',ma='吗嘛妈马码',zai='在再载',
    le='了乐',lv='绿旅吕律率',nv='女',zhong='中重种钟',guo='国过果',
    men='们门',yi='一以已意亿易',xiang='想向像相项香象',xian='先现线县限显',
    xing='行性型星醒',hang='行航杭',an='安按案暗',bei='北被备杯',jing='京经静景',
    da='大打达答',you='有又由友右',pin='拼品频',yin='音因引印银',fa='发法',
    shuo='说',hui='会回灰汇',xia='下夏吓',qu='去取区曲',ba='吧把八爸',
    jian='见件间建键简',lei='类累雷',yao='要药摇',zhe='这着者',na='那拿哪',
    chong='重冲虫',chang='长常场厂唱',zhang='张章长涨',chou='抽愁臭筹',xi='西系洗细喜希习',ai='爱哎唉艾',dang='当党档',
    hen='很狠恨',di='地第低底弟',jin='进今金近仅尽紧',qian='前钱千签浅',
    ci='次词此辞',chuang='窗床创闯',qiao='敲桥巧瞧',zi='字子自',
    wen='问文温闻稳',ge='个各哥歌格').items():
    for i,c in enumerate(chars): learn(c,p,90-i)
# Lower the rank of traditional-only forms while keeping them selectable.
variants=sys.argv[2]
with (bz2.open if variants.endswith('.bz2') else open)(variants,'rt',encoding='utf8') as f:
    for line in f:
        if not line.startswith('U+'): continue
        code, field, value=line.strip().split('\t',2)
        if field != 'kSimplifiedVariant' or code in value.split(): continue
        c=chr(int(code[2:],16))
        for p,weight in scores.get(c,{}).items():
            if weight < 75: scores[c][p]=max(1,weight//6)
with Path('Data/hanzi.tsv').open('w',encoding='utf8') as f:
    print('# Modified from Unicode 15.1 Unihan_Readings. See UNICODE-LICENSE.txt.',file=f)
    for c in sorted(scores):
        for p,n in sorted(scores[c].items()):
            print(p,c,n,sep='\t',file=f)
