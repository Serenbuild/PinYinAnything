"""Entitlement allowlist and basic source regression checks."""
from pathlib import Path
import plistlib, re, sys
def load(path):
    return plistlib.loads(Path(path).read_bytes())
for filename in ['Mac/Sandbox.entitlements', *sys.argv[1:]]:
    if load(filename) != {'com.apple.security.app-sandbox': True}:
        raise SystemExit('Unexpected entitlements')
p=load('Mac/Info.plist')
if p['InputMethodConnectionName'] != p['CFBundleIdentifier']+'_Connection':
    raise SystemExit('Unexpected IMK connection')
blocked = re.compile(r'NSURL|NWConnection|CFNetwork|NSPasteboard|AVCapture|CGEventTap|'
    r'addGlobalMonitor|AXUIElement|NSLog|os_log|setMarkedText|'
    r'NSUserDefaults|NSFileManager|ofstream|fopen|std::c(?:out|err)|'
    r'\b(?:socket|connect|sendto|getaddrinfo|system|popen|printf|write)\s*\(')
for name in ['Core','Mac']:
    for f in Path(name).rglob('*'):
        if f.suffix in {'.hpp','.h','.c','.cc','.cpp','.swift','.m','.mm'}:
            if blocked.search(f.read_text()): raise SystemExit(f'Check API use in {f}')
print('Sandbox allowlist and source checks passed')
pairs=set()
words=set()
for name in ['hanzi','words']:
    for line in Path('Data/'+name+'.tsv').read_text().splitlines():
        if line.startswith('#'): continue
        key, text, score=line.split('\t')
        if not re.fullmatch("[a-z]+('[a-z]+)*",key) or not 0<int(score)<=250:
            raise SystemExit('Invalid row in '+name)
        if name=='hanzi':
            if len(text)!=1 or (key,text) in pairs: raise SystemExit('Bad character entry')
            pairs.add((key,text))
        else:
            readings=key.split("'")
            if (key,text) in words or len(text)!=len(readings) or not all(x in pairs for x in zip(readings,text)):
                raise SystemExit('Check phrase: '+text)
            words.add((key,text))
print(len(set(c for _,c in pairs)), 'characters,',len(words),'phrases checked')
