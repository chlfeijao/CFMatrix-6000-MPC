import subprocess,numpy as np,tempfile,wave,os
from pathlib import Path
os.chdir(Path(__file__).resolve().parents[3])
host=['third_party/mpc-plugin-sdk/.sdk-tools/host_sim','platform/mpc/CFMatrix/build/native/cfmatrix-6000.so','render']
def render(*params,patch=0,notes='0:48:107:1.2',seconds=3):
 with tempfile.NamedTemporaryFile(suffix='.wav') as file:
  subprocess.check_output(host+['--out',file.name,'--program',str(patch),'--notes',notes,'--seconds',str(seconds)]+[p for v in params for p in ['--set',v]],stderr=subprocess.STDOUT)
  with wave.open(file.name,'rb') as w:return np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2).astype(float)/32768
def rms(a):return np.mean(a*a)**.5
if __name__=='__main__':
 plain=render()
 controls={'Chorus':'Chorus Mix=100','Phaser':'Phaser Mix=100','Dist':'Dist Type=4',
           'Boost':'Boost=75','EQ':'EQ Low Gain=24','Delay':'Delay Send=85',
           'Reverb':'Reverb Send=80','Shimmer':'Shim Send=85'}
 assert np.array_equal(plain,render(*controls.values()))
 for param in ['Vintage On=1','Body=0','Drive=0','Res Comp=0']:
  assert rms(plain-render(param))>0.00001,param
 for name in controls:
  switch=name+' On=1'
  solo=render(switch)
  print(name,rms(plain-solo))
  assert rms(plain-solo)>.00001,name
  assert np.array_equal(solo,render(switch,*[v for k,v in controls.items() if k!=name])),name
  assert rms(solo-render(switch,controls[name]))>.00001,name
 all_on=[k+' On=1' for k in controls]
 stack=render(*all_on)
 assert rms(stack[:,0]-stack[:,1])>.0001
 for switch in all_on:
  assert rms(stack-render(*[x for x in all_on if x!=switch]))>.00001,switch
 for effect,count in [('Delay',22),('Reverb',3)]:
  for i in range(count):
   a=render(effect+' On=1',f'{effect} Mode={i}',seconds=1)
   assert rms(a)>0 and np.max(abs(a))<1,i
 print('PASS: 8 solo effects, isolation, combined chain, individual bypass and all modes')
