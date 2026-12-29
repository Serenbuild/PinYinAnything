"""Entitlement allowlist and basic source regression checks."""
from pathlib import Path
import plistlib, re, sys
def load(path):
    return plistlib.loads(Path(path).read_bytes())
p=load('Mac/Info.plist')
allowed = {
    'com.apple.security.app-sandbox': True,
    'com.apple.security.temporary-exception.mach-register.global-name': [p['InputMethodConnectionName']],
}
for filename in ['Mac/Sandbox.entitlements', *sys.argv[1:]]:
    if load(filename) != allowed:
        raise SystemExit('Unexpected entitlements')
if p['InputMethodConnectionName'] != p['CFBundleIdentifier']+'_Connection':
    raise SystemExit('Unexpected IMK connection')
blocked = re.compile(r'URLSession|NSURLConnection|NWConnection|CFNetwork|UIPasteboard|NSPasteboard|AVCapture|CGEventTap|'
    r'addGlobalMonitor|AXUIElement|NSLog|os_log|'
    r'UserDefaults|ofstream|fopen|std::c(?:out|err)|'
    r'\b(?:socket|connect|sendto|getaddrinfo|system|popen|printf)\s*\(')
for name in ['Core','Mac']:
    for f in Path(name).rglob('*'):
        if f.suffix in {'.hpp','.h','.c','.cc','.cpp','.swift','.m','.mm'}:
            source=f.read_text()
            # Marked text may only carry the fixed placeholders in PYAMark.
            if f!=Path('Mac/HostGuard.m') and 'setMarkedText' in source or source.count('setMarkedText')>1:
                raise SystemExit(f'Unexpected marked text in {f}')
            if f==Path('Mac/HostGuard.m') and 'kind==PYAMarkComposing ? @"\\u3000" : kind==PYAMarkShield ? @"\\u200B" : @"";' not in source:
                raise SystemExit('Unexpected marked text content')
            if f!=Path('Mac/Store.swift') and re.search(r'FileManager|\bwrite\s*\(|Data\(contentsOf:|writeToURL:|writeToFile:|dataWithContentsOfURL:|URLWithString:',source):
                raise SystemExit(f'Unexpected storage API in {f}')
            if f==Path('Mac/Store.swift') and ('try bytes.write(to: temp, options: .atomic)' not in source or 'Darwin.rename(temp.path, file.path)' not in source or source.count('.write(')!=1):
                raise SystemExit('Unexpected personal storage path')
            if blocked.search(source): raise SystemExit(f'Check API use in {f}')
print('Sandbox allowlist and source checks passed')
pairs=set()
words=set()
for name in ['hanzi','words','technical','everyday','lexicon','idioms']:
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

common=set()
for line in Path('Data/common.tsv').read_text().splitlines():
    if line.startswith('#'): continue
    key,text=line.split('\t')
    readings=key.split("'")
    if key.replace("'",'') in common or not 2<=len(text)<=6 or len(text)!=len(readings) or not all(x in pairs for x in zip(readings,text)):
        raise SystemExit('Check everyday word: '+text)
    common.add(key.replace("'",''))
print(len(common),'optional everyday words checked')
for line in Path('Data/parts.tsv').read_text().splitlines():
    if line.startswith('#'): continue
    key, text, score=line.split('\t')
    if not re.fullmatch("[a-z]+('[a-z]+)+",key) or len(text)!=1 or not 0<int(score)<=250:
        raise SystemExit('Invalid component row')

shortcuts=set()
for line in Path('Data/extras.tsv').read_text().splitlines():
    key,*items=line.split()
    if not re.fullmatch('[a-z]+',key) or key in shortcuts or not items or len(set(items))!=len(items):
        raise SystemExit('Invalid shortcut: '+key)
    shortcuts.add(key)
print(len(shortcuts),'shortcuts checked')
symbols=set()
for line in Path('Data/symbols.tsv').read_text().splitlines():
    key,*items=line.split('\t')
    if not re.fullmatch('[a-z]+',key) or key in symbols or key in shortcuts or not 1<=len(items)<=2 or len(set(items))!=len(items) or any(re.search('[a-z一-鿿]',i) for i in items):
        raise SystemExit('Invalid symbol: '+key)
    symbols.add(key)
print(len(symbols),'symbol spellings checked')

for row in Path('Data/context.tsv').read_text().splitlines():
    if row.startswith('#'): continue
    tokens=row.split('\t')
    if len(tokens)<2 or not all(re.fullmatch('[一-鿿]{1,6}', token) for token in tokens):
        raise SystemExit('Invalid local context example')

# Setup is not part of the keyboard process. It may install and register the
# payload, but must never monitor typing, use the network or touch the store.
setup = load("Installer/Info.plist")
assert setup["CFBundleIdentifier"] != p["CFBundleIdentifier"]
assert p["CFBundleIconFile"] == setup["CFBundleIconFile"] == "PinYinAnything.icns"
assert p["TISIconIsTemplate"] and p["TISIntendedLanguage"] == "zh-Hans"
for path in Path('Installer').glob('*.swift'):
    source=path.read_text()
    if blocked.search(source) or re.search(r'NSEvent|CGEvent|Personal\.v1|AppLanguages\.v1|TISSelectInputSource|NSAppleScript|AuthorizationExecuteWithPrivileges',source):
        raise SystemExit('Unexpected installer capability in '+str(path))
print("Installer separation and icon declaration checks passed")

sourceID = p['TISInputSourceID']
assert sourceID == p['CFBundleIdentifier'] == 'com.serenbuild.inputmethod.PinYinAnything'
assert 'ComponentInputModeDict' not in p
assert p['tsInputMethodCharacterRepertoireKey'] == ['Hans']
for locale in ['zh-Hans','en']:
    assert '"'+sourceID+'" = "PinYinAnything";' in Path('Mac',locale+'.lproj','InfoPlist.strings').read_text()
startup = Path('Mac/Application.swift').read_text()
assert not any(token in startup for token in ['NSAlert', '请先安装到', '/AppTranslocation/', '/Volumes/', '/Applications'])
print("Stable single-source identity and noninteractive startup checks passed")
