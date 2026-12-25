#!/usr/bin/env python3
"""tools/fatcheck.py DISK.img: list the files on a Windows-formatted image, and check that no
clusters are lost or shared. "FATs equal: False" is normal: Apple's OS only updates the first."""
import struct,sys
d=open(sys.argv[1],'rb').read(); st=struct.unpack_from('<I',d,446+16+8)[0]*512; b=d[st:st+512]
spc=b[13]; res=struct.unpack_from('<H',b,14)[0]; fs=struct.unpack_from('<I',b,36)[0]
f1=d[st+res*512:st+(res+fs)*512]; f2=d[st+(res+fs)*512:st+(res+2*fs)*512]; print('FATs equal:',f1==f2)
F=lambda c:struct.unpack_from('<I',f1,c*4)[0]&0xfffffff
used=set(); base=st+(res+2*fs)*512-2*spc*512
def chain(c):
    o=[]
    while 2<=c<0xffffff8:
        assert c not in used,'cross-linked %d'%c
        used.add(c);o.append(c);c=F(c)
    return b''.join(d[base+c*spc*512:base+(c+1)*spc*512] for c in o),len(o)
def walk(c,p):
    x,_=chain(c);l=''
    for i in range(0,len(x),32):
        e=x[i:i+32]
        if e[0]==0:break
        if e[0]==0xe5:l='';continue
        if e[11]==15:l=(e[1:11]+e[14:26]+e[28:32]).decode('utf-16le','replace').split('\0')[0]+l;continue
        n=l or e[:11].decode('latin1');l=''
        c2=struct.unpack_from('<H',e,20)[0]<<16|struct.unpack_from('<H',e,26)[0];sz=struct.unpack_from('<I',e,28)[0]
        if e[11]&8 or e[0]==46:continue
        if e[11]&16:print(p+n+'/');walk(c2,p+n+'/')
        else:
            y,k=chain(c2) if c2 else (b'',0); assert k==-(-sz//(spc*512)),(n,k,sz)
            print(p+n,sz,y[:min(sz,28)].hex() if 'Data' in p else '')
walk(2,'/'); lost=[c for c in range(2,len(f1)//4) if F(c) and c not in used]; print('lost clusters:',lost)
