import json
from pathlib import Path
from collections import Counter
root=Path(__file__).resolve().parents[1]/'CFMatrix'
raw=(root/'skins/TUI.json').read_text()
assert 'Show Overlay' not in raw and 'MenuOverlay' not in raw and 'KnobOverlay' not in raw
tabs=json.loads(raw)['pageData']['tabs']
ids=list(map(int,(root/'src/selectors.h').read_text().strip().split(',')))
params=json.loads((root/'build/params.json').read_text())['params']
types=Counter()
used=set()
for tab in tabs:
    rows=tab['componentDefinition']['componentsData']
    targets=set()
    for row in rows:
        x,y,w,h=map(int,row['bounds']['bounds'].split())
        assert 0<=x<x+w<=1280 and 0<=y<y+h<=628,(tab['tabName'],row)
        typ=row['componentData']['type']
        types[typ]+=1
        for ref in row['handle remapping']['map']:
            if ref['value']=='CurrentSubTab':
                b=row['componentData']['data']
                assert b['numButtonsInGroup']==7 and 0<=b['buttonId']<7
                continue
            i=int(ref['value'].split()[1])
            assert i in range(len(params))
            targets.add(i)
            used.add(i)
    for n,i in enumerate(ids):
        if i in targets and tab["tabName"]!="PATCHES":assert {304+2*n,305+2*n}<=targets
assert set(ids)<=used and set(range(274,295))<=used and set(range(1,159))<=used
assert len(params)==464 and len(tabs)==22 and len(ids)==65
print(len(tabs),'pages, no overlays, checked bounds and parameter links:',types)
ssd=tabs[6]['componentDefinition']['componentsData']
assert [r['handle remapping']['map'][0]['value'] for r in ssd if r['bounds']['acceptsHWFocus']=='Yes']==['Parameter 434']
wheel=next(x['value'] for x in json.loads(raw)['pageData']['componentDefinitions']['localComponentDefinitions'] if x['key']=='cfWheel')
assert wheel['disableCoarseDataWheel']
assert any(a['onAction']=='Enter Pressed' and a['handler']=='Toggle Switch' and a['handleName']=='Parameter 438' for a in wheel['actions'])
m=json.loads((root/'skins/Q-Links.json').read_text())['Screen Mode Q-Links']['map'][6]
assert m['SubTab']==7 and m['Bank Direction']=='RowTopDown'
assert [m['Q-Links']['Q-Link '+str(i)] for i in range(13,17)]==[434,435,436,437]
print('PASS: SSD focus, fine wheel, Enter action and four Screen Q-Links')
touch=next(x['value'] for x in json.loads(raw)['pageData']['componentDefinitions']['localComponentDefinitions'] if x['key']=='cfTap')
assert not touch['ignoreMousePresses'] and not touch['componentsData']
assert [(a['onAction'],a['handler'],a['handleName']) for a in touch['actions']]==[('Mouse Down','Toggle Switch','Data')]
assert {int(r['handle remapping']['map'][0]['value'].split()[1]) for r in ssd if r['componentData']['type']=='cfTap'}==set(range(274,286))|set(range(438,447))|set(range(458,464))
print('PASS: 28 explicit SSD touch actions')
buttons={int(c['handle remapping']['map'][0]['value'].split()[1]):tuple(map(int,c['bounds']['bounds'].split())) for c in ssd if c['componentData']['type']=='cfTap'}
for up,down in [(458,459),(283,284)]:
    x,y,w,h=buttons[up]
    assert buttons[down][0]==x and buttons[down][1]>=y+h
assert buttons[458][0]<buttons[283][0]
assert [p['name'] for p in params[434:438]]==['Scroll 1x','Scroll 1.5x','Scroll 2x','Scroll 3x']
assert all(p['min']==0 and p['max']==512 for p in params[434:438])
print('PASS: vertical ROW/PAGE pairs and four scroll rates')
