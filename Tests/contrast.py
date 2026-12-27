"""Check the sRGB values used by the candidate window without a graphical session."""
import re
from pathlib import Path
source = Path('Mac/Panel.swift').read_text()
def luminance(value):
    def linear(n):
        x = n / 255
        return x / 12.92 if x <= .04045 else ((x + .055) / 1.055)**2.4
    return sum(w * linear((value >> shift) & 255)
               for w, shift in zip((.2126, .7152, .0722), (16, 8, 0)))

def color(name, mode):
    args = re.search(r'static let '+name+r' = (?:pair|rgb)\(([^)]+)\)', source)[1].split(',')
    return luminance(int(args[mode if len(args)==2 else 0], 16))

for mode in (0, 1):
    for text, surface in [('ink','paper'),('hint','paper'),('onSelected','selected')]:
        a, b = sorted((color(text,mode), color(surface,mode)))
        ratio = (b+.05)/(a+.05)
        print(('light','dark')[mode],text,round(ratio,2))
        if ratio < 7: raise SystemExit('Low candidate contrast')
assert '.controlAccentColor' not in source
for mode in (0, 1):
    for text in ('ink','hint'):
        a,b=sorted((color(text,mode),color('hover',mode)))
        if (b+.05)/(a+.05)<4.5: raise SystemExit('Low hover contrast')
