# SPDX-License-Identifier: GPL-3.0-only
"""Rebuild 1.0.0 controls using the user's original 0.1.3 panel resources."""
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
  if handle=='CurrentSubTab' and data['data']['buttonId']==5:data['data']['buttonId']=6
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
# File Explorer. Only the item encoder accepts hardware focus; Enter toggles
# an independent action, so moving the wheel never loads a sound.
tab=deepcopy(tabs[5])
tab.update(tabName='SSD',fnKeySubIndex=6,qlinkBoundsData=['913 391 340 107'])
ch=rows(tab);template=deepcopy(ch[1]);del ch[1:]
file='panel0_6.png'
ch[0]['componentData']['data']['image']=file
bg=Image.new('RGB',(1280,628),'#20232d')
d=ImageDraw.Draw(bg)
d.rectangle((0,0,1280,628),'#191d27')
d.rectangle((0,0,890,628),'#242936')
d.rectangle((888,0,891,628),'#376ca4')
logo=Image.open(base/'panel0_5.png').crop((16,17,418,94)).resize((310,59),Image.Resampling.LANCZOS)
bg.paste(logo,(930,550))
def keycap(id,name,x,y,w,h,fill='#323b4d',size=22):
 d.rounded_rectangle((x,y,x+w,y+h),6,fill,'#49566b',1)
 txt(x+w//2,y+h//2,name,size,white,'mm')
 push(id,x,y,w,h)
# An explicit touch action works even when the image on a key is transparent.
tap=deepcopy(next(i for i in defs if i['key']=='cfSwitch')['value'])
tap['componentsData']=[]
tap['actions']=[dict(version=1,onAction='Mouse Down',handler='Toggle Switch',handleName='Data',additionalData='')]
defs.append({'key':'cfTap','value':tap})
def push(id,x,y,w,h):
 c=control(button,'Tap'+str(id),id,box(x,y,w,h))
 c['componentData']['type']='cfTap'
 c['componentData']['data']=dict(version=1,handleName='Data')
 ch.append(c)
for j,s in enumerate(['←','→','↑','↻']):
 keycap([439,440,282,285][j],s,14+j*65,12,58,54,size=28)
d.rounded_rectangle((276,12,751,66),5,'#10141e','#435374')
display('Path',294,290,12,450,54,25)
jump('BANKS',5,762,12,112,54)
for k,(name,x,w) in enumerate([('CFMatrix',14,165),('Matrix-1000',186,209),('Matrix-6',402,174),('User',583,144),('ROM',734,140)]):
 keycap(442+k,name,x,75,w,48,'#303d52',20)
strip=Image.new('RGBA',(860,392*9))
for i in range(1,9):
 a=ImageDraw.Draw(strip);y=i*392+(i-1)*49
 a.rounded_rectangle((0,y,859,y+47),4,'#194e90','#519aea')
 a.rectangle((0,y+2,5,y+45),'#9ad2ff')
strip.resize((430,196*9),Image.Resampling.LANCZOS).save(out/'selection.png')
bar=control(rows(tabs[0])[1],'Selection',447,box(14,132,860,392))
bar['componentData']['data'].update(image='selection.png',numFrames=9)
ch.append(bar)
for k in range(8):
 y=132+k*49
 d.rectangle((14,y,874,y+48),'#11151e' if k%2==0 else '#1a1f2b')
 display('Item '+str(k),286+k,35,y,660,48,29)
 display('Type '+str(k),449+k,710,y,154,48,24,True)
 push(274+k,14,y,860,49)
d.rectangle((14,533,874,536),'#3268aa')
keycap(460,'LIBRARY',14,546,176,67,'#304b70')
keycap(461,'+ IMPORT BANK',198,546,253,67,'#215da2')
keycap(462,'★  FAVORITES',459,546,227,67,'#304b70')
keycap(463,'±  FAV',694,546,180,67,'#304b70')
keycap(441,'DRIVES',907,12,357,54)
keycap(282,'BACK',907,75,357,54)
for j,(name,up,down) in enumerate([('ROW',458,459),('PAGE',283,284)]):
 for k,id in enumerate((up,down)):
  keycap(id,('▲   ' if not k else '▼   ')+name,907+183*j,138+68*k,174,59,'#2a3241',21)
keycap(438,'OPEN   ↵',907,276,357,68,'#1967b7',27)
display("Position",448,907,346,205,45,24,True)
txt(1112,368,"PAGE",16,blue)
display("Page counter",457,1164,346,98,45,24,True)
d.rounded_rectangle((913,391,1253,490),8,"#222b3b")
txt(1041,419,"SCROLL",23,blue)
txt(1041,457,"Push to open",20)
for i,v in enumerate(["1×","1.5×","2×","3×"]):
 x=913+i*86
 d.rounded_rectangle((x,496,x+82,546),5,"#2d384d")
 txt(x+41,509,"Q"+str(i+1),15,blue,"mm")
 txt(x+41,532,v,20,white,"mm")
# Four physical controls in the first Q-Link row of Screen mode.
dial=deepcopy(next(i for i in defs if i['key']=='cfKnob')['value'])
dial['disableCoarseDataWheel']=True
dial['actions'].append(dict(version=1,onAction='Enter Pressed',handler='Toggle Switch',handleName='Parameter 438',additionalData=''))
focus,knob,_=dial['componentsData']
focus['bounds']['bounds']='0 0 340 107'
knob['bounds']['bounds']='10 5 96 96'
# Endless encoders repeat at 0/64/128 without a visual jump on recenter.
import math
reel=Image.new('RGBA',(60,60*129))
for n in range(129):
 face=Image.new('RGBA',(204,204))
 paint=ImageDraw.Draw(face)
 for r,colour in [(98,'#101218'),(93,'#7397c4'),(89,'#161924'),(78,'#42465b'),(75,'#11131c')]:
  paint.ellipse((102-r,102-r,102+r,102+r),colour)
 for r in range(70,0,-1):
  v=29+(70-r)//3
  paint.ellipse((102-r,102-r,102+r,102+r),(v,v+1,v+10))
 angle=2*math.pi*(n%64)/64
 def radial(r):return (102+round(r*math.sin(angle)),102-round(r*math.cos(angle)))
 paint.line([radial(29),radial(72)],white,8)
 paint.ellipse([v-5 for v in radial(89)]+[v+5 for v in radial(89)],blue)
 reel.paste(face.resize((60,60),Image.Resampling.LANCZOS),(0,60*n))
reel.save(out/'encoder.png')
knob['componentData']['data'].update(filmStrip='encoder.png',numFrames=129)
dial['componentsData']=[focus,knob]
defs.append({'key':'cfWheel','value':dial})
controlDial=control(template,'Scroll',434,box(913,391,340,107))
controlDial['componentData']['type']='cfWheel'
ch.append(controlDial)
bg.save(out/file)
tabs.insert(6,tab)
m=deepcopy(maps[5]);m['SubTab']=7
m['Bank Direction']='RowTopDown'
m['Q-Links']={'Q-Link '+str(i):434+i-13 if i>=13 else -1 for i in range(1,17)}
maps.insert(6,m)
for file,content in [('TUI.json',ui),('Q-Links.json',q)]:
 (out/file).write_text(json.dumps(content,indent=4,ensure_ascii=False))
