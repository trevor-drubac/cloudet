import struct
h=14695981039346656037; M=2**64-1; x=1.5; rnd=1
for i in range(1000):
    rnd=(rnd*1103515245+12345)&0xffffffff
    h=((h^((rnd>>16)&255))*1099511628211)&M
    x=x*1.0009765625+1.0/(i+1)
    if i%7==3: h=(h+(int(x*100.0)&0xffffffff))&M
    h=((h<<(i&7))|(h>>(64-(i&7)-(1 if i%8==0 else 0))))&M
print("-DEXPECT_HI=0x%xu -DEXPECT_LO=0x%xu"%(h>>32,h&0xffffffff))
