from effects import *
for size in [32,64,128,256,512]:
 log=subprocess.check_output(host[:2]+['test','--notes','48,52,55,59,62,67','--seconds','3','--playing','--block',str(size),'--seed',str(size)],text=True,stderr=subprocess.STDOUT)
 print(size,log.split('Result:')[-1].strip())
 assert '0 failures' in log and 'byte-identical' in log
def chord(*args,patch=0):
 return render(*args,patch=patch,notes='0:48:109:0.65,0:60:100:0.65',seconds=1)
silent=[i for i in range(100) if rms(chord(patch=i))<1.e-6]
print('100 factory renders. Silent:',silent)
assert not silent
plain=chord()
for setting in ['Vintage On=1','Arp=1','Chord=1','VCF FREQ=100']:
 assert rms(plain-chord(setting))>1.e-5,setting
assert rms(plain-chord(patch=1))>1.e-5
print('PASS: Vintage, arp, chord, filter and program selection')
