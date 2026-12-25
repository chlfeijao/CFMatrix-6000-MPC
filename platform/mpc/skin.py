# SPDX-License-Identifier: GPL-3.0-only
"""Rebuild 1.0.2 controls using the user's original 0.1.3 panel resources."""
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
for tab in tabs:
 title=tab['tabName']
 if title=='FILES':continue
 file=rows(tab)[0]['componentData']['data']['image']
 bg=Image.open(base/file).convert('RGB')
 d=ImageDraw.Draw(bg)
 if tab['fnKeyIndex']==0:
  if title!='PATCHES':
   for y in range(63,111):
    v=49-y//40;d.line((925,y,1279,y),(v,v+1,v+11))
   txt(942,82,f"{tab['fnKeySubIndex']+1:02}  /  06     HERITAGE",17,blue)
 ch=rows(tab)
 for c in ch.copy():
  data=c['componentData']
  x,y,w,h=map(int,c['bounds']['bounds'].split())
  handles=c['handle remapping']['map']
  if not handles:continue
  handle=handles[0]['value']
  if handle=='CurrentSubTab':data['data']['numButtonsInGroup']=6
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
 bg.save(out/file)
# VAULT 1.1. Native geometry, 31 contiguous local indices, and the CFMatrix
# SDK component templates. Palette conversion leaves the logo and knob intact.
import numpy as np
for path in (root/'vault/assets').glob('spv*.png'):
 a=np.array(Image.open(path).convert('RGBA'))
 r,g,b=[v.astype(float) for v in a[:,:,:3].transpose(2,0,1)]
 amber=(r>g*1.2)&(g>b*1.1)
 led=((b>r*1.12)&(g>r*1.15)&(b>150))|((b>g*1.2)&(r>g)&(b>140))
 if path.name=='spv_bg.png':
  for mask in (amber,led):mask[15:390,468:628]=False
 a[amber,:3]=np.clip(np.column_stack((r[amber]*.30+3,r[amber]*.64+5,r[amber]*.94+12)),0,255)
 a[led,:3]=np.column_stack((b[led]*.57,b[led]*.78,b[led]))
 sprite=Image.fromarray(a)
 if path.name=='spv_bg.png':
  logo=Image.open(base/'panel0_5.png').crop((16,17,418,94)).convert('RGBA').resize((236,45),Image.Resampling.LANCZOS)
  sprite.paste(logo,(804,567))
 sprite.save(out/path.name)
idx=json.loads((root/'vault/indices.json').read_text())
(root/'CFMatrix/src/vault/keys.inc').write_text(''.join('"'+k+'",\n' for k in sorted(idx,key=idx.get)))
tab=tabs[5]
tab.update(tabName='VAULT',qlinkBoundsData=['18 18 1244 540'])
ch=rows(tab);encoder=deepcopy(ch[1]);del ch[1:]
ch[0]['componentData']['data']['image']='spv_bg.png'
def bind(k):return 464+idx['spv_'+k]
def action(k,b,on='press',off='idle'):
 c=control(button,k,bind(k),b)
 c['componentData']['data'].update(onImage='spv_'+on+'.png',offImage='spv_'+off+'.png')
 ch.append(c)
def caption(k,b,z=22,align='left',color='fff7f2e5'):
 c=control(label,k+' text',bind(k),b)
 style=c['componentData']['data']['textStyle']
 style.update(colour=color,justification=align+' verticallyCentred')
 style['font'].update(name='Roboto',style='Medium',height=float(z))
 ch.append(c)
rot=deepcopy(next(i['value'] for i in defs if i['key']=='cfKnob'))
rot['actions']=[a for a in rot['actions'] if a['onAction']=='Mouse Down']
focus,knob,_=rot['componentsData']
for c in (focus,knob):c['bounds']['bounds']='0 0 140 140'
focus['componentData']['data'].update(backgroundColour='222468b7',outlineColour='ff98caff',backgroundInset=0.,outlineThickness=2.)
style=deepcopy(label['componentData']['data']['textStyle'])
style.update(colour='00000000',justification='horizontallyCentred verticallyCentred')
style['font'].update(name='Roboto',style='Regular',height=22.)
knob['componentData']['data']=dict(version=4,knobType='ValueSlider',textStyle=style,dragOrientation='Vertical',handleName='Data')
rot['componentsData']=[focus,knob]
defs.append(dict(key='spvRotary',value=rot))
c=control(encoder,'Encoder',464,'478 247 140 140')
c['componentData']['type']='spvRotary'
c['bounds']['acceptsHWFocus']='Yes'
ch.append(c)
action('focus','485 198 126 37','focus_patches','focus_banks')
for key,x,w in [('bank',44,404),('patch',648,588)]:
 caption(key+'_count',box(x+w-106,18,100,46),18,'right','ff98caff')
 for i in range(10):
  name=key+'_'+str(i+1)
  y=86+i*45
  caption(name,box(x+15,y,w-27,45))
  action(name,box(x,y,w,45),key+'_on',key+'_off')
for x,name in [(487,'prev'),(552,'next')]:
 action('page_'+name,box(x,435,57,48))
 action(name,box(x,499,57,48))
caption('page','471 392 154 42',17,'horizontallyCentred','ff98caff')
caption('path','32 569 364 42',20)
caption('refresh','1060 568 188 44',17,'horizontallyCentred','ff98caff')
action('refresh','1060 568 188 44','refresh_on','refresh_off')
maps[5]['Bank Direction']='RowTopDown'
maps[5]['Q-Links']={'Q-Link '+str(i):464 if i==13 else -1 for i in range(1,17)}
def key(i,x,y,w,h,title,lit=False):
 d.rounded_rectangle((x,y,x+w-1,y+h-1),7,'#18395e' if lit else '#232c3c','#68baff' if lit else '#647188',2)
 txt(x+w//2,y+h//2,title,21,white,'mm')
 push(i,x,y,w,h)
bg=Image.open(out/'spv_bg.png');d=ImageDraw.Draw(bg)
for j,(x,w,title) in enumerate([(402,76,'FAV -'),(486,144,'FAVORITES'),(638,76,'FAV +')]):
 key(495+j,x,565,w,50,title,j==1)
bg.save(out/'spv_bg.png')
# Keep VAULT and ENDLESS in the same function bank for direct navigation.
seq=deepcopy(tab);seq.update(tabName='ENDLESS',fnKeySubIndex=4,qlinkBoundsData=['2 0 1265 615'])
tabs[4].update(fnKeyIndex=3,fnKeySubIndex=4)
tabs.insert(15,tabs[4]);tabs[4]=seq
maps[4].update(Tab=4,SubTab=5)
maps.insert(15,maps[4]);maps[4]=deepcopy(maps[5]);maps[4]['SubTab']=5
maps[4]['Q-Links']={'Q-Link '+str(i+1):v for i,v in enumerate([511,512,513,514,509,510,515,516,505,506,507,508,498,499,500,-1])}
ch=rows(seq);del ch[1:]
ch[0]['componentData']['data']['image']='endless.png'
bg=Image.new('RGB',(1280,628),'#151b26');d=ImageDraw.Draw(bg)
for y in [65,159,520]:d.line((12,y,1268,y),fill='#42719a',width=2)
def value(i,x,y,w,h):
 c=control(label,'Value'+str(i),i,box(x,y,w,h))
 st=c['componentData']['data']['textStyle'];st.update(colour='fff7f2e5',justification='horizontallyCentred verticallyCentred')
 st['font']['height']=23.
 ch.append(c)
def dial(i,x,y,w,h):
 c=control(encoder,'Edit'+str(i),i,box(x,y,w,h))
 c['componentData']['type']='seqDial'+str(i)
 v=deepcopy(rot)
 for a in v['componentsData']:a['bounds']['bounds']=box(0,0,w,h)
 defs.append(dict(key='seqDial'+str(i),value=v));ch.append(c)
txt(16,33,'ENDLESS',26)
for i,x,w,title in [(498,171,184,'TRACKS'),(499,445,168,'TRACK'),(500,710,316,'PATCH')]:
 txt(x,33,title,18,blue)
 d.rounded_rectangle((x+84,7,x+77+w,58),6,'#080e18','#527798',2)
 value(i,x+134,7,w-108,51)
 for side in (0,1):
  xx=x+84+(w-56)*side
  txt(xx+24,33,'›' if side else '‹',32,blue,'mm')
  push(524+2*(i-498)+side,xx,7,48,51)
d.rounded_rectangle((1120,7,1258,58),6,'#154574','#68baff',2);txt(1189,32,'VAULT',22,white,'mm')
jump=deepcopy(next(c for c in rows(tabs[0]) if c['handle remapping']['map'] and c['handle remapping']['map'][0]['value']=='CurrentSubTab'))
jump['bounds']['bounds']='1120 7 138 51';ch.append(jump)
for j,title in enumerate(['SEQ','REC','HOLD','CRANK']):
 x=18+233*j
 d.rounded_rectangle((x,79,x+220,143),7,'#263246','#647188',2)
 txt(x+25,111,title,22);value(501+j,x+128,83,81,56);push(501+j,x,79,220,64)
value(523,951,79,299,64)
v=deepcopy(next(a['value'] for a in defs if a['key']=='cfKnob'))
for a,b in zip(v['componentsData'],['0 0 196 140','48 0 100 100','0 101 196 38']):a['bounds']['bounds']=b
v['componentsData'][2]['componentData']['data']['textStyle'].update(justification='horizontallyCentred verticallyCentred',colour='fff7f2e5')
defs.append(dict(key='endKnob',value=v))
for j,title in enumerate(['NOTE VALUE','SWING','GATE','DIRECTION','PATTERN','ROTATE','OCTAVE','VEL MODE','CRANK POS','ROOT','SEQ FILE','CLOCK']):
 x=9+211*(j%6);y=163+178*(j//6)
 txt(x+98,y+17,title,19,blue,'mm')
 if j==10:
  value(516,x,y+36,196,58);dial(516,x,y+36,196,58)
  key(517,x,y+104,94,56,'SAVE');key(518,x+102,y+104,94,56,'LOAD')
 else:
  c=control(encoder,title,505+j-(j==11),box(x,y+34,196,140))
  c['componentData']['type']='endKnob';ch.append(c)
for i,title in enumerate(['REST','TIE','UNDO','CLEAR']):key(519+i,19+i*231,541,219,67,title)
bg.paste(logo,(988,552));bg.save(out/'endless.png')
for file,content in [('TUI.json',ui),('Q-Links.json',q)]:
 (out/file).write_text(json.dumps(content,indent=4,ensure_ascii=False))
