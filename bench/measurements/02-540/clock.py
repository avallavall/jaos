import time
b0=time.time()-time.monotonic(); last=b0; t0=time.monotonic(); n=0
m0=time.clock_gettime(time.CLOCK_BOOTTIME)-time.monotonic()
while time.monotonic()-t0<100:
    time.sleep(.05); d=time.time()-time.monotonic()
    if abs(d-last)>.01: n+=1; print(f"{time.monotonic()-t0:7.2f} s: step {d-last:+.3f}")
    last=d
print("steps",n,"drift",round(last-b0,4),"boottime-monotonic change",round(time.clock_gettime(time.CLOCK_BOOTTIME)-time.monotonic()-m0,4))
