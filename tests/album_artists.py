# python3 tests/album_artists.py OUT MANY FIRST makes an iTunesDB: a library with album artists, and with the orders that syncing apps store. FIRST: 22 comes before 4
import sys,os,struct; sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','tools')); import mkmusic as M
out,many,first=sys.argv[1],int(sys.argv[2]),int(sys.argv[3])
S=[] # title, artist, album, album artist, track
for t,(ti,ar) in enumerate([('Intro','Jay-Z'),('Empire State','Jay-Z & Alicia Keys'),('Run This Town','Jay-Z, Rihanna & Kanye West'),('Young Forever','Jay-Z & Mr Hudson')]): S.append((ti,ar,'The Blueprint 3','Jay-Z',t+1))
for t,(ti,ar) in enumerate([('Hey','Zebra'),('Ho','Abba'),('Let\'s Go','The Ramones'),('Nice','Björk')]): S.append((ti,ar,'Movie Hits','Various Artists',t+1))
for t in range(3): S.append(('Yellow %d'%t,'The Beatles','Yellow',None,t+1))
for t in range(2): S.append(('Same %d'%t,'Air','Moon Safari','Air',t+1))
S.append(('Gimme Shelter','Merry Clayton, The Rolling Stones','Let It Bleed','The Rolling Stones',1)); S.append(('Live with Me','The Rolling Stones','Let It Bleed','The Rolling Stones',2))
S.append(('Nobody',None,'Nowhere','Solo Album Artist',1)); S.append(('Nothing',None,None,None,1))
import random; random.seed(4)
for i in range(many): a='Band %04d'%random.randrange(many//12+1); S.append(('Song %05d'%i,a+(' feat. Guest %d'%random.randrange(900) if i%3==0 else ''),'Album of '+a,a,i%12+1))
random.Random(1).shuffle(S)
songs=items=b''
for n,(ti,ar,al,aa,t) in enumerate(S):
    x=[M.text(1,ti),M.text(2,':iPod_Control:Music:F00:A.mp3')]
    if al: x.append(M.text(3,al))
    if ar and not first: x.append(M.text(4,ar))
    if aa: x.append(M.text(22,aa))
    if ar and first: x.append(M.text(4,ar))
    songs+=M.chunk(b'mhit',0x9c,b''.join(x),fields=[(12,'I',len(x)),(16,'I',100+n),(20,'I',1),(28,'B',1),(29,'B',1),(36,'I',24000000),(40,'I',200000),(44,'I',t),(56,'I',128),(60,'I',44100<<16)])
    items+=M.chunk(b'mhip',0x4c,b'',fields=[(16,'I',n+1),(24,'I',100+n)])
key=lambda s:(s or '~').lower().removeprefix('the ')
def order(kind,f):
    ix=sorted(range(len(S)),key=lambda i:f(S[i])); body=struct.pack('<II',kind,len(S))+bytes(40)+struct.pack('<%dI'%len(ix),*ix)
    return b'mhod'+struct.pack('<IIIII',24,24+len(body),52,0,0)+body
orders=order(3,lambda s:key(s[0]))+order(4,lambda s:(key(s[2]),s[4]))+order(5,lambda s:(key(s[1]),key(s[2]),s[4]))+order(7,lambda s:key(s[1]))+order(18,lambda s:key(s[1]))
main=M.chunk(b'mhyp',0x6c,M.text(1,'iPod')+orders+items,fields=[(12,'I',6),(16,'I',len(S)),(20,'I',1)])
sets=[M.chunk(b'mhsd',0x60,M.chunk(b'mhlt',0x5c,songs,len(S)),fields=[(12,'I',1)]),M.chunk(b'mhsd',0x60,M.chunk(b'mhlp',0x5c,main,1),fields=[(12,'I',2)])]
open(out,'wb').write(M.chunk(b'mhbd',0x68,b''.join(sets),fields=[(12,'I',1),(16,'I',9),(20,'I',2)]))
