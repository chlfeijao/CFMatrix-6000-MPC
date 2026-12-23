# SPDX-License-Identifier: GPL-3.0-only
"""Rebuild 0.1.4 controls using the user's original 0.1.3 panel resources."""
from generate import *
from copy import deepcopy
from PIL import Image,ImageDraw,ImageFont
base=root/'base013'
out=root/'CFMatrix/skins'
ui=json.loads((base/'TUI.json').read_text())
page=ui['pageData']
tabs=page['tabs']
q=json.loads((base/'Q-Links.json').read_text())
maps=q['Screen Mode Q-Links']['map']
defs=page['componentDefinitions']['localComponentDefinitions']
defs[:]=[d for d in defs if 'overlay' not in d['key']]
for d in defs:
 v=d['value']
 v['actions']=[a for a in v['actions'] if a['handler']!='Show Overlay']
 if d['key']=='cfSelect':
  label=v['componentsData'][-1]
  label['bounds']['bounds']='36 44 234 59'
  style=label['componentData']['data']['textStyle']
  style['font']['height']=22.
  style['justification']='horizontallyCentred verticallyCentred'
def rows(t):return t['componentDefinition']['componentsData']
def box(*a):return ' '.join(map(str,a))
def control(template,name,param,b):
 c=deepcopy(template)
 c['componentData']['name']=name
 c['bounds']['bounds']=b
 c['handle remapping']['map'][0]['value']=param if isinstance(param,str) else 'Parameter '+str(param)
 return c
button=deepcopy(rows(tabs[5])[-1])
label=deepcopy(rows(tabs[5])[6])
def push(id,x,y,w,h):
 ch.append(control(button,'Key'+str(id-169),id,box(x,y,w,h)))
white='#f7f2e5';blue='#98caff'
def txt(x,y,s,z=20,c=white,anchor='lm',limit=None):
 font=ImageFont.truetype('DejaVuSans-Bold.ttf',z)
 while limit and font.getlength(s)>limit:
  z-=1;font=ImageFont.truetype('DejaVuSans-Bold.ttf',z)
 d.text((x,y),s,font=font,fill=c,anchor=anchor)
def jump(title,idx,x,y,w,h):
 d.rounded_rectangle((x,y,x+w,y+h),6,'#245088')
 txt(x+w//2,y+h//2,title,23,white,'mm')
 c=control(button,title,'CurrentSubTab',box(x,y,w,h))
 c['componentData']['data'].update(buttonId=idx,numButtonsInGroup=7)
 ch.append(c)
def display(title,id,x,y,w,h,z,center=False):
 c=control(label,title,id,box(x,y,w,h))
 style=c['componentData']['data']['textStyle']
 style['font']['height']=float(z)
 if center:style['justification']='horizontallyCentred verticallyCentred'
 ch.append(c)
for tab in tabs:
 title=tab['tabName']
 file=rows(tab)[0]['componentData']['data']['image']
 bg=Image.open(base/file).convert('RGB')
 d=ImageDraw.Draw(bg)
 if tab['fnKeyIndex']==0:
  if title!='PATCHES':
   for y in range(63,111):
    v=49-y//40;d.line((925,y,1279,y),(v,v+1,v+11))
   txt(942,82,f"{tab['fnKeySubIndex']+1:02}  /  07     HERITAGE",17,blue)
 ch=rows(tab)
 for c in ch.copy():
  data=c['componentData']
  x,y,w,h=map(int,c['bounds']['bounds'].split())
  handles=c['handle remapping']['map']
  if not handles:continue
  handle=handles[0]['value']
  if handle=='CurrentSubTab':data['data']['numButtonsInGroup']=7
  if data['type']=='cfSelect':
   j=int(handle.split()[1])
   d.rounded_rectangle((x+13,y+45,x+292,y+103),5,'#0d1017','#4c5970',2)
   for z in range(2):
    txt(x+25+255*z,y+73,'›' if z else '‹',34,blue,'mm')
    push(304+2*selectors.index(j)+z,x+153*z,y+39,153,76)
  if data['type'] in ['cfSwitch','cfKnob'] and title!='PATCHES':
   d.rectangle((x+108,y+21,x+302,y+58),'#1e202a')
   if data['type']=='cfSwitch':txt(x+114,y+34,data['name'],18,blue,limit=182)
   else:txt(x+113,y+40,data['name'],17,limit=182)
 if title=='FILES':
  for y in range(535,623):
   v=49-y//40;d.line((260,y,1002,y),(v,v+1,v+11))
  jump('BROWSE SSD / USB   ›',6,320,538,640,76)
 bg.save(out/file)
tab=deepcopy(tabs[5])
tab.update(tabName='SSD',fnKeySubIndex=6,qlinkBoundsData=['436 2 476 115'])
ch=rows(tab);del ch[2:]
file='panel0_6.png'
ch[0]['componentData']['data']['image']=file
bg=Image.open(base/'panel0_5.png').convert('RGB')
d=ImageDraw.Draw(bg)
for y in range(628):
 v=49-y//40
 if y>=127:d.line((0,y,1279,y),(v,v+1,v+11))
 if y<117:d.line((920,y,1279,y),(v,v+1,v+11))
txt(942,42,'SSD',29)
jump('‹ FILES',5,1060,20,195,78)
for k,lab in enumerate(['UP','PREV','NEXT','RESCAN']):
 x=[18,18,963,963][k];y=[140,535,535,140][k]
 d.rounded_rectangle((x,y,x+296,y+72),6,'#22569b')
 txt(x+148,y+36,lab,23,white,'mm');push(282+k,x,y,296,72)
display('Directory',294,320,140,640,72,24,True)
for k in range(8):
 x=18+624*(k//4);y=224+76*(k%4)
 d.rounded_rectangle((x,y,x+610,y+68),5,'#131722')
 display('SSD row '+str(k),286+k,x+14,y,580,68,23)
 push(274+k,x,y,610,68)
txt(640,571,'DRIVE   /   FOLDER   /   SYX • MID   /   PATCH',19,blue,'mm')
bg.save(out/file)
tabs.insert(6,tab)
m=deepcopy(maps[5]);m['SubTab']=7;m['Q-Links']['Q-Link 13']=0
maps.insert(6,m)
for file,content in [('TUI.json',ui),('Q-Links.json',q)]:
 (out/file).write_text(json.dumps(content,indent=4,ensure_ascii=False))
