from effects import *
for comp in [0,1]:
 def level(res):
  a=render('VCF FREQ=120','VCF KEYBOARD=0','VCF FM=0','VCF PRESSURE=0','VCF ENV 1=0','VCF FM BY ENV 3=0','VCF FM BY PRESS=0','Res Comp='+str(comp),'VCF RESONANCE='+str(res),notes='0:36:95:2',seconds=2)
  return 20*np.log10(rms(a[4410:]))
 v=level(0)
 print('Res Comp',comp,'dB vs 0',[(i,round(float(level(i)-v),2)) for i in [16,32,48,63]])
