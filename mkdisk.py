"""mkdisk.py FIRMWARE OUT [folder | hostfile:/Path/On/Ipod ...]  -> MBR + firmware partition + FAT32"""
import os,struct,sys
S=512;SPC=8;FWS=63;FWN=32*2048;DATA=FWS+FWN;TOT=300*2048;RES=32
n=TOT; fatsz=((n-RES)//SPC*4+S-1)//S+1
img=bytearray((DATA+TOT)*S)
fw=open(sys.argv[1],'rb').read(); img[FWS*S:FWS*S+len(fw)]=fw
ent=lambda t,s,c,a=0: struct.pack('<B3sB3sII',a,b'\xfe\xff\xff',t,b'\xfe\xff\xff',s,c)
img[446:478]=ent(0,FWS,FWN,0x80)+ent(0x0b,DATA,TOT); img[510:512]=b'\x55\xaa'
bs=bytearray(512); bs[0:11]=b'\xeb\x58\x90MSWIN4.1'
struct.pack_into('<HBHBHHBHHHII',bs,11,S,SPC,RES,2,0,0,0xf8,0,63,255,DATA,TOT)
struct.pack_into('<IHHIHH',bs,36,fatsz,0,0,2,1,6); bs[64]=0x80;bs[66]=0x29;bs[67:71]=b'IPOD';bs[71:82]=b'IPOD       ';bs[82:90]=b'FAT32   ';bs[510:512]=b'\x55\xaa'
fat=[0x0ffffff8,0x0fffffff]; blobs={}
def alloc(data):
    k=max(1,-(-len(data)//(SPC*S))); c=len(fat)
    fat.extend([c+i+1 for i in range(k-1)]+[0x0fffffff]); blobs[c]=data; return c
def sfn(name,used):
    b,_,e=''.join(c if c.isascii() else '_' for c in name.upper()).partition('.'); b=b.replace(' ',''); 
    if name==name.upper() and name.isascii() and len(b)<=8 and len(e)<=3: r=b.ljust(8)+e.ljust(3)
    else:
        i=1
        while True:
            r=b[:6].ljust(6,'_')[:6]+'~%d'%i+e[:3].ljust(3)
            if r not in used: break
            i+=1
    used.add(r); return r.encode('ascii')
def lfn(name,s):
    if name==name.upper() and name.isascii() and len(name)<=12: return b''
    c=0
    for x in s: c=((c&1)<<7)+(c>>1)+x&255
    u=name.encode('utf-16le'); 
    if len(u)%26: u+=b'\0\0'; u=u.ljust(-(-len(u)//26)*26,b'\xff')
    k=len(u)//26; o=b''
    for i in range(k,0,-1):
        p=u[(i-1)*26:i*26]; o+=bytes([i|(0x40 if i==k else 0)])+p[:10]+b'\x0f\0'+bytes([c])+p[10:22]+b'\0\0'+p[22:]
    return o
de=lambda s,a,c,l: s+bytes([a,0,0])+struct.pack('<HHHHHHHI',0,0x3521,0x3521,c>>16,0,0x3521,c&0xffff,l)
tree={k:{} for k in ('iPod_Control','Notes','Contacts','Calendars')}; tree['iPod_Control']={'iTunes':{},'Device':{},'Music':{'F00':{}}}
args=[]
for a in sys.argv[3:]:
    if not os.path.isdir(a): args.append(a); continue
    a=a.rstrip('/'); top=os.path.dirname(a)
    args+=[os.path.join(r,f)+':/'+os.path.relpath(os.path.join(r,f),top or '.') for r,_,fs in sorted(os.walk(a)) for f in sorted(fs)]
for a in args:
    h,_,p=a.partition(':'); *d,f=p.strip('/').split('/'); t=tree
    for x in d: t=t.setdefault(x,{})
    t[f]=open(h,'rb').read() if h else b''
def build(t,me,parent):
    out=b'' if me==2 else de(b'.          ',0x10,me,0)+de(b'..         ',0x10,0 if parent==2 else parent,0)
    used=set()
    if me==2: out+=de(b'IPOD       ',8,0,0)
    for k,v in t.items():
        s=sfn(k,used)
        if isinstance(v,dict): c=alloc(b''); blobs[c]=build(v,c,me); assert len(blobs[c])<=SPC*S; out+=lfn(k,s)+de(s,0x10,c,0)
        else: c=alloc(v) if v else 0; out+=lfn(k,s)+de(s,0x20,c,len(v))
    return out
r=alloc(b''); assert r==2; blobs[2]=build(tree,2,2)
b=DATA*S; img[b:b+512]=bs; img[b+6*S:b+6*S+512]=bs
fi=bytearray(512); fi[0:4]=b'RRaA'; fi[484:488]=b'rrAa'; struct.pack_into('<II',fi,488,(n-RES-2*fatsz)//SPC-len(fat),len(fat)); fi[510:512]=b'\x55\xaa'; img[b+S:b+2*S]=fi
F=struct.pack('<%dI'%len(fat),*fat)
for i in (0,1): o=b+(RES+i*fatsz)*S; img[o:o+len(F)]=F
for c,d in blobs.items(): o=b+(RES+2*fatsz+(c-2)*SPC)*S; img[o:o+len(d)]=d
open(sys.argv[2],'wb').write(img)
