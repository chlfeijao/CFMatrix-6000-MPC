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
                assert b['numButtonsInGroup']==6 and 0<=b['buttonId']<6
                continue
            i=int(ref['value'].split()[1])
            assert i in range(len(params))
            targets.add(i)
            used.add(i)
    for n,i in enumerate(ids):
        if i in targets and tab["tabName"]!="PATCHES":assert {304+2*n,305+2*n}<=targets
assert set(ids)-used=={253} and set(range(464,535))<=used and set(range(1,159))<=used
assert len(params)==535 and len(tabs)==22 and len(ids)==65
print(len(tabs),'pages, no overlays, checked bounds and parameter links:',types)
assert tabs[5]['tabName']=='VAULT' and not any(t['tabName'] in ('FILES','SSD') for t in tabs)
vault=tabs[5]['componentDefinition']['componentsData']
assert [r['handle remapping']['map'][0]['value'] for r in vault if r['bounds']['acceptsHWFocus']=='Yes']==['Parameter 464']
m=json.loads((root/'skins/Q-Links.json').read_text())['Screen Mode Q-Links']['map'][5]
assert m['SubTab']==6 and m['Bank Direction']=='RowTopDown'
assert {k:v for k,v in m['Q-Links'].items() if v!=-1}=={'Q-Link 13':464,'Q-Link 14':532,'Q-Link 15':533,'Q-Link 16':534}
buttons={int(c['handle remapping']['map'][0]['value'].split()[1])-464:tuple(map(int,c['bounds']['bounds'].split())) for c in vault if c['componentData']['type']=='Button'}
for n in range(10):
    assert buttons[3+n]==(44,86+45*n,404,45)
    assert buttons[14+n]==(648,86+45*n,588,45)
assert buttons[29]==(487,435,57,48) and buttons[30]==(552,435,57,48)
assert buttons[24]==(487,499,57,48) and buttons[25]==(552,499,57,48)
assert buttons[1]==(485,198,126,37) and buttons[28]==(1060,568,188,44)
assert not (set(range(458,464))&used)
print('PASS: single VAULT, original kit geometry, 31 bindings, Q-Link 13, favorites')
