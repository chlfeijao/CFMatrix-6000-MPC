# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import re,json
root=Path(__file__).resolve().parent
dest=root/'CFMatrix/src'
src=(root/'../../app/ui/patch.c').read_text()
fields={}
for group,body in re.findall(r'static const row_t (\w+)\[\] = \{(.*?)\};',src,re.S):
 for label,num,remote,lo,hi,typ in re.findall(r'\{"([^"]+)", (\d+), (-?\d+), (-?\d+), (-?\d+), (\w+)\}',body):
  fields[int(num)]=(group+' '+label,int(lo),int(hi))
for i in range(10):
 for j,(key,lo,hi) in enumerate([('Source',0,20),('Amount',-63,63),('Dest',0,32)]):
  fields[104+3*i+j]=(f'Mod {i+1} '+key,lo,hi)
assert sorted(fields)==list(range(8,134))
(dest/'fields.h').write_text(''.join('{"%s",%d,%d},\n'%fields[i] for i in sorted(fields)))
choices={int(r['key'].split()[1]):r['value'] for r in json.loads((root/'base013/TUI.json').read_text())['pageData']['replacementStrings']}
fx=json.loads((root/'fx.json').read_text())
(dest/'fx.h').write_text(''.join('{"%s",%d,%d,%d,%d,%d},\n'%tuple(f[:6]) for f in fx))
(dest/'display.h').write_text(''.join('case %d: { static const char* const labels[] = {%s}; if(n>=0 && n<%d){out=labels[n];return true;}break;}\n'%(i,','.join(map(json.dumps,v)),len(v)) for i,v in choices.items()))
selectors=sorted(i for i,v in choices.items() if len(v)>2)
assert len(selectors)==65
(dest/'selectors.h').write_text(','.join(map(str,selectors))+'\n')
