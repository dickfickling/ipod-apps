#!/usr/bin/env python3
"""Find where the functions of one of Apple's OS images are in another. Needs: pip install capstone

    tools/match_os.py OLD.bin OLD_CODE_END NEW.bin NEW_CODE_END [ADDRESS...]

For the 3G and 4G: work/osos.bin 14d000 work/osos4g.bin 165000. Addresses are in the old one, in hex; without any, all the
pairs are listed. "pair" is what it's fairly sure of: the two look alike and like nothing else, or functions that are pairs
call them at the same places. After it are the most alike, 1.00 being the same but for addresses. Check them by eye.
It found nearly everything in system/ipod4g.h in half a minute.
"""
import capstone, collections, difflib, math, re, struct, sys
if len(sys.argv) < 5: sys.exit(__doc__)
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM); md.skipdata = True
def word(o, a): return struct.unpack_from('<I', o, a)[0] if 0 <= a < len(o) - 3 else 0
def text(o, a):
    a &= 0xfffffff
    e = o.find(b'\0', a, a + 60); t = o[a:e] if 0 < a < len(o) and e > 0 else b''
    return repr(t.decode('latin1')) if len(t) > 3 and all(32 <= c < 127 for c in t) else ''

def build(m):
    o, n = m; W=struct.unpack('<%dI'%(n//4),o[:n])
    T=collections.Counter()
    for i,w in enumerate(W):
        if w>>24==0xeb or (w>>24==0xea):
            off=w&0xffffff; off-=(off>>23)<<24; t=i*4+8+off*4
            if 0<=t<n and (w>>24==0xeb or W[t//4]>>16 in(0xe92d,) ): T[t]+=1
    # anything that starts with push after a return
    for i in range(1,len(W)):
        p=W[i-1]
        if W[i]>>16==0xe92d and W[i]&0x4000: T[i*4]+=0
    S=sorted(T); F={}
    ins={i.address:i for i in md.disasm(o[:n],0)}
    for k,a in enumerate(S):
        end=min(S[k+1] if k+1<len(S) else n,a+0x3000); toks=[]; calls=[]; x=a
        while x<end:
            i=ins.get(x); 
            if not i: break
            w=W[x//4]; mn=i.mnemonic
            if (w>>25)&7==5:
                off=w&0xffffff; off-=(off>>23)<<24; t=x+8+off*4
                if w>>24&1 or not a<=t<end: calls.append(t); toks.append('call')
                else: toks.append(mn+('+' if t>x else '-'))
            elif mn.startswith('ldr') and '[pc' in i.op_str:
                im=int(i.op_str.split('#')[1].split(']')[0],0) if '#' in i.op_str else 0
                l=word(o,x+8+im)
                s=text(o,l)
                toks.append('lit:'+(s if s else hex(l) if l<0x3000 or (l>>24 and all(32<=c<127 for c in l.to_bytes(4,'big'))) else '?'))
            elif mn=='.byte' or (mn.startswith(('andeq','eorseq','eorsne')) ): pass
            else:
                imm=re.findall(r'#(-?\w+)',i.op_str); toks.append(mn+(','.join(imm)))
            x+=4
        F[a]=(toks,calls)
    return F
def feats(t):
    c=collections.Counter(t); c.update(zip(t,t[1:])); c.update(zip(t,t[1:],t[2:])); return c

A, B = (build((open(f, 'rb').read(), int(n, 16))) for f, n in (sys.argv[1:3], sys.argv[3:5]))
fa={a:feats(t) for a,(t,_) in A.items()}; fb={a:feats(t) for a,(t,_) in B.items()}
df=collections.Counter(); 
for f in fb.values(): df.update(f.keys())
for f in fa.values(): df.update(f.keys())
N=len(fa)+len(fb); idf={k:math.log(N/v) for k,v in df.items()}
inv=collections.defaultdict(list)
for b,f in fb.items():
    for k,v in f.items():
        if df[k]<400: inv[k].append(b)
wt=lambda f:sum(idf[k]*v for k,v in f.items())
wb={b:wt(f) for b,f in fb.items()}
def best(a,n=4):
    f=fa[a]; c=collections.Counter()
    for k,v in f.items():
        if df[k]<400:
            for b in inv[k]: c[b]+=idf[k]*min(v,fb[b][k])
    wa=wt(f); r=[]
    for b,_ in c.most_common(40):
        i=sum(idf[k]*min(v,fb[b][k]) for k,v in f.items()); r.append((2*i/(wa+wb[b]+1e-9),b))
    return sorted(r,reverse=True)[:n]

M={}
if 1:
    for a in A:
        if len(A[a][0])<6: continue
        r=best(a,2)
        if r and r[0][0]>.8 and (len(r)<2 or r[0][0]-r[1][0]>.1): M[a]=(r[0][1],r[0][0])
    votes=collections.defaultdict(collections.Counter)
    for rnd in range(4):
        votes.clear()
        for a,(b,s) in M.items():
            ca,cb=A[a][1],B[b][1]
            if len(ca)==len(cb):
                for x,y in zip(ca,cb): votes[x][y]+=1
            else:
                ta=[t for t in A[a][0]]; tb=[t for t in B[b][0]]
                ia=[i for i,t in enumerate(ta) if t=='call']; ib=[i for i,t in enumerate(tb) if t=='call']
                pa={i:k for k,i in enumerate(ia)}; pb={i:k for k,i in enumerate(ib)}
                for bl in difflib.SequenceMatcher(None,ta,tb,False).get_matching_blocks():
                    if bl.size<4: continue
                    for z in range(bl.size):
                        if bl.a+z in pa and bl.b+z in pb: votes[ca[pa[bl.a+z]]][cb[pb[bl.b+z]]]+=1
        new=0
        for x,c in votes.items():
            (y,n),=c.most_common(1); t=sum(c.values())
            if n/t>.7 and (n>1 or t==1) and x not in M and x in A and y in B: M[x]=(y,-n); new+=1
        if not new: break

for a in [int(x, 16) for x in sys.argv[5:]] or sorted(M):
    if a not in A: print('%x is not the start of a function' % a); continue
    print('%6x  pair %-7s' % (a, '%x' % M[a][0] if a in M else '-'), ' '.join('%x:%.2f' % (b, s) for s, b in best(a, 3)) if sys.argv[5:] else '')
