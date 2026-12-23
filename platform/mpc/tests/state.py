from effects import *
for size in (32,64,128,256,512):
 for n in range(10):
  log=subprocess.check_output(host[:2]+['test','--notes','48,52,55,59,62,67','--seconds','3','--playing','--block',str(size),'--seed',str(size)],text=True,stderr=subprocess.STDOUT)
  assert '0 failures' in log and 'byte-identical' in log,log
 print('PASS: 10 state round-trips, block',size)
