# SPDX-License-Identifier: GPL-3.0-only
"""Rebuild 1.0.1 controls using the user's original 0.1.3 panel resources."""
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
style['font'].update(name='Roboto',style='Regular',height=20.)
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
caption('path','32 569 754 42',20)
caption('refresh','1060 568 188 44',17,'horizontallyCentred','ff98caff')
action('refresh','1060 568 188 44','refresh_on','refresh_off')
maps[5]['Bank Direction']='RowTopDown'
maps[5]['Q-Links']={'Q-Link '+str(i):464 if i==13 else -1 for i in range(1,17)}
for file,content in [('TUI.json',ui),('Q-Links.json',q)]:
 (out/file).write_text(json.dumps(content,indent=4,ensure_ascii=False))
