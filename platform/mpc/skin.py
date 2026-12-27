# SPDX-License-Identifier: GPL-3.0-only
"""Rebuild 1.0.4 controls using the user's original 0.1.3 panel resources."""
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
maps[5]['Q-Links']={'Q-Link '+str(i):[464,532,533,534][i-13] if i>=13 else -1 for i in range(1,17)}
def key(i,x,y,w,h,title,lit=False):
 d.rounded_rectangle((x,y,x+w-1,y+h-1),7,'#18395e' if lit else '#232c3c','#68baff' if lit else '#647188',2)
 txt(x+w//2,y+h//2,title,21,white,'mm')
 push(i,x,y,w,h)
bg=Image.open(out/'spv_bg.png');d=ImageDraw.Draw(bg)
for j,(x,w,title) in enumerate([(402,76,'FAV -'),(486,144,'FAVORITES'),(638,76,'FAV +')]):
 key(495+j,x,565,w,50,title,j==1)
bg.save(out/'spv_bg.png')
# Keep VAULT and STEP SEQUENCER in the same function bank for direct navigation.
seq=deepcopy(tab);seq.update(tabName='STEP SEQUENCER',fnKeySubIndex=4,qlinkBoundsData=['2 0 1265 615'])
tabs[4].update(fnKeyIndex=3,fnKeySubIndex=4)
tabs.insert(15,tabs[4]);tabs[4]=seq
maps[4].update(Tab=4,SubTab=5)
maps.insert(15,maps[4]);maps[4]=deepcopy(maps[5]);maps[4]['SubTab']=5
maps[4]['Q-Links']={'Q-Link '+str(i+1):v for i,v in enumerate([513,514,516,515,509,510,511,512,505,506,507,508,498,499,500,501])}
ch=rows(seq);del ch[1:]
ch[0]['componentData']['data']['image']='step_sequencer.png'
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
txt(20,20,'STEP',22);txt(20,44,'SEQUENCER',19)
for i,x,w,title in [(498,171,184,'TRACKS'),(499,445,168,'TRACK'),(500,710,316,'PATCH')]:
 txt(x,42,title,18,blue)
 d.rounded_rectangle((x+84,7,x+77+w,58),6,'#080e18','#527798',2)
 value(i,x+134,7,w-108,51)
 for side in (0,1):
  xx=x+84+(w-56)*side
  txt(xx+24,33,'›' if side else '‹',32,blue,'mm')
  push(524+2*(i-498)+side,xx,7,48,51)
d.rounded_rectangle((1120,7,1258,58),6,'#154574','#68baff',2);txt(1189,32,'VAULT',22,white,'mm')
jump=deepcopy(next(c for c in rows(tabs[0]) if c['handle remapping']['map'] and c['handle remapping']['map'][0]['value']=='CurrentSubTab'))
jump['bounds']['bounds']='1120 7 138 51';ch.append(jump)
for j,title in enumerate(['SEQ','REC','HOLD','CRANK','MUTE','SOLO']):
 x=12+180*j
 param=[501,502,503,504,530,531][j]
 d.rounded_rectangle((x,79,x+171,143),7,'#253147' if j<4 else '#1c3952','#647188',2)
 txt(x+12,111,title,20);value(param,x+98,83,69,56);push(param,x,79,171,64)
value(523,1092,79,166,64)
seqids=[505,506,507,508,509,510,511,512,513,514,516,515]
for j,title in enumerate(['NOTE VALUE','SWING','GATE','DIRECTION','PATTERN','ROTATE','OCTAVE','VEL MODE','CRANK POS','ROOT','SEQ FILE','CLOCK']):
 x=15+314*(j%4);y=163+118*(j//4)
 d.rounded_rectangle((x,y,x+305,y+113),7,'#1b2331','#30445e',1)
 if j==10:
  txt(x+15,y+28,title,18,blue)
  value(516,x+140,y+3,106,48);dial(516,x+140,y+3,106,48)
  key(517,x+9,y+55,139,50,'SAVE');key(518,x+157,y+55,139,50,'LOAD')
 else:
  txt(x+112,y+36,title,19,blue)
  ch.append(control(encoder,title,seqids[j],box(x,y,306,115)))
for i,title in enumerate(['REST','TIE','UNDO','CLEAR']):key(519+i,19+i*231,541,219,67,title)
bg.paste(logo,(988,552));bg.save(out/'step_sequencer.png')
# A-D correspond to Q-Link rows 13..16, 9..12, 5..8 and 1..4.
for page,mapping in zip(tabs,maps):
 ch=rows(page)
 path=out/ch[0]['componentData']['data']['image']
 bg=Image.open(path).convert('RGB');d=ImageDraw.Draw(bg)
 links=mapping['Q-Links']
 def badge(x,y,id):
  qnum=next((k for k in range(1,17) if links['Q-Link '+str(k)]==id),None)
  if not qnum:return
  group=(16-qnum)//4
  col=['#75c8ff','#88d6ba','#eac082','#c9acff'][group]
  d.rounded_rectangle((x,y,x+35,y+22),4,'#101722',col)
  txt(x+18,y+11,'ABCD'[group]+str((qnum-1)%4+1),15,col,'mm')
 if page is seq:
  for x,i in [(210,498),(484,499),(746,500),(141,501)]:badge(x,5 if i!=501 else 70,i)
  for j,id in enumerate(seqids):badge(279+314*(j%4),169+118*(j//4),id)
 elif page is tab:
  for x,y,i in [(473,174,464),(224,29,532),(847,29,533),(920,29,534)]:badge(x,y,i)
  for i in range(3):
   c=control(encoder,'Vault Q'+str(i+2),532+i,box(*[(210,18,62,48),(838,18,62,48),(914,18,48,48)][i]))
   c['componentData']['type']='vaultQ'+str(i)
   v=deepcopy(rot)
   for a in v['componentsData']:a['bounds']['bounds']='0 0 '+ ' '.join(c['bounds']['bounds'].split()[2:])
   defs.append(dict(key='vaultQ'+str(i),value=v))
   c['bounds']['acceptsHWFocus']='No'
   ch.append(c)
 else:
  for c in ch:
   if c['componentData']['type'] not in ('cfKnob','cfSwitch','cfSelect'):continue
   x,y,w,h=map(int,c['bounds']['bounds'].split())
   id=int(c['handle remapping']['map'][0]['value'].split()[1])
   badge(x+w-40,y+4,id)
 bg.save(path)
# Navigation generated after all base tabs.
# 8 sub-tabs under the first function key. The last three are mixers and VAULT.
for m in range(2):
 t=deepcopy(tab);t.update(tabName='MIXER '+str(m*8+1)+'-'+str(m*8+8),fnKeySubIndex=5+m,qlinkBoundsData=[])
 ch=rows(t);del ch[1:]
 file='mix'+str(m)+'.png';ch[0]['componentData']['data']['image']=file
 bg=Image.new('RGB',(1280,628),'#141c29');d=ImageDraw.Draw(bg)
 txt(25,42,t['tabName'],32);txt(390,42,'TRACK LEVELS     /     MUTE     /     SOLO',21,blue)
 bg.paste(logo,(1010,18))
 links={'Q-Link '+str(k):-1 for k in range(1,17)}
 for k in range(8):
  n=m*8+k;i=536+3*n;x=16+314*(k%4);y=88+(k//4)*265
  links['Q-Link '+str(13+k%4-4*(k//4))]=i
  d.rounded_rectangle((x,y,x+301,y+246),10,'#1b2739','#46688b',2)
  txt(x+20,y+32,'TRACK  %02d'%(n+1),24);txt(x+249,y+32,'AB'[k//4]+str(k%4+1),21,blue)
  txt(x+117,y+87,'VOLUME',18,blue)
  ch.append(control(encoder,'Level '+str(n+1),i,box(x,y+52,306,115)))
  for j,name in enumerate(['MUTE','SOLO']):
   xx=x+9+144*j
   d.rounded_rectangle((xx,y+171,xx+139,y+232),6,'#203e59','#6b92b4')
   txt(xx+9,y+201,name,18)
   value(i+1+j,xx+74,y+174,63,55);push(i+1+j,xx,y+171,139,61)
 bg.save(out/file)
 tabs.insert(5+m,t);maps.insert(5+m,{'Tab':1,'SubTab':6+m,'Bank Direction':'RowTopDown','Q-Links':links})
tab['fnKeySubIndex']=7;maps[7]['SubTab']=8
ch=rows(tab);bg=Image.open(out/'spv_bg.png').convert('RGB');d=ImageDraw.Draw(bg)
d.rectangle((705,560,1055,624),fill='#191d28')
key(535,724,565,170,52,'PATCH ROM',True)
d.rectangle((1057,561,1256,623),fill='#191d28')
for c in ch:
 if c['componentData']['name'] in ('refresh','refresh text'):c['bounds']['bounds']='910 566 178 52'
bg.paste(logo.resize((157,30)),(1100,576));bg.save(out/'spv_bg.png')
# Scale the vertical axis only to reserve a fixed touch strip.
def shorter(s):
 x,y,w,h=map(int,s.split())
 return box(x,round(y*580/628),w,round((y+h)*580/628)-round(y*580/628))
for item in defs:
 for c in item['value']['componentsData']:
  if c['bounds']['boundsType']=='Absolute':c['bounds']['bounds']=shorter(c['bounds']['bounds'])
for t in tabs:
 t['qlinkBoundsData']=[]
 for c in rows(t):
  c['bounds']['bounds']=shorter(c['bounds']['bounds'])
  for r in c['handle remapping']['map']:
   if r['value']=='CurrentSubTab':c['componentData']['data'].update(buttonId=7,numButtonsInGroup=8)
# Non-F1 groups use shared local panels, so shortcuts never resolve to
# unrelated sub-tabs on the host. Keep an explicit return button.
targets=[0,4,7,3]
for k,ix in enumerate(targets):
 comp=deepcopy(tabs[ix]['componentDefinition'])
 for c in comp['componentsData']:
  for r in c['handle remapping']['map']:
   if r['value']=='CurrentSubTab':
    r['value']='Local/5/cfQuick';c['componentData']['data'].update(buttonId=3,numButtonsInGroup=5)
 defs.append(dict(key='cfQuick'+str(k),value=comp))
for t in tabs:
 ch=rows(t);native=t['fnKeyIndex']==0
 if not native:
  for c in ch:
   c['bounds'].update(version=2,additionalInvalidatingHandles=['IndexedEnabling/0/5/Local/5/cfQuick'])
  for k in range(4):
   c=control(encoder,'Quick '+str(k),0,'0 0 1280 580')
   c['componentData']['type']='cfQuick'+str(k)
   c['bounds'].update(version=2,acceptsHWFocus='Children',additionalInvalidatingHandles=[f'IndexedEnabling/{k+1}/5/Local/5/cfQuick'])
   ch.append(c)
 titles=['MAIN','STEP SEQUENCER','BROWSER','FILTER']+(['MIX 1–8','MIX 9–16'] if native else ['RETURN'])
 for k,title in enumerate(titles):
  l=round(k*1280/len(titles));w=round((k+1)*1280/len(titles))-l
  c=control(button,'Go '+title,'CurrentSubTab' if native else 'Local/5/cfQuick',box(l,580,w,48))
  imgs=[]
  for on in range(2):
   file=f'nav{len(titles)}_{k}_{on}.png';imgs.append(file)
   bg=Image.new('RGB',(w,48),'#194474' if on else '#111b2b');d=ImageDraw.Draw(bg)
   d.line((0,0,w,0),fill='#67baff' if on else '#365376',width=3)
   d.line((0,0,0,48),fill='#405167')
   txt(w//2,25,title,19,white if on else blue,'mm')
   bg.save(out/file)
  c['componentData']['data'].update(buttonId=([0,4,7,3,5,6][k] if native else (k+1)%5),numButtonsInGroup=8 if native else 5,offImage=imgs[0],onImage=imgs[1])
  ch.append(c)
# MPC draws regular images at native resolution.
for group in [rows(t) for t in tabs]+[item['value']['componentsData'] for item in defs]:
 for c in group:
  kind=c['componentData']['type']
  data=c['componentData']['data']
  if kind not in ('Image','Button') or data.get('imageType')=='FilmStrip' or c['bounds']['boundsType']!='Absolute':continue
  _,_,w,h=map(int,c['bounds']['bounds'].split())
  for key in ('image','offImage','onImage'):
   file=data.get(key)
   if not file or file=='hit_area.png':continue
   with Image.open(out/file) as im:
    if im.size==(w,h) or (kind=='Button' and im.width<=w and im.height<=h):continue
    dest=f'fit_{w}_{h}_{file}'
    im.resize((w,h),Image.Resampling.LANCZOS).save(out/dest)
    data[key]=dest
for file,content in [('TUI.json',ui),('Q-Links.json',q)]:
 (out/file).write_text(json.dumps(content,indent=4,ensure_ascii=False))
