# Writes games/claw/brushes/level<N>tiles.lua: which tiles lie next to each other in the original maps, and how often.
#
#   claw.py <maps> <tiles> <output directory>
#
# maps   path of the original maps with %d for the level, e.g. "CLAW/Assets/LEVEL%d/WORLDS/WORLD.WWD"
# tiles  directory with LEVEL<N>/ACTION.png and ACTION.json (atlases of Zax37/Claw2, bin/BaseAssets/TILES)
#
# Needs numpy and Pillow. The brushes themselves, level<N>.lua, are written by hand.
import json,sys
from collections import Counter,defaultdict
import numpy as np
from PIL import Image
from wwd import load
def atlas(l):
    base='%s/LEVEL%d/ACTION'%(sys.argv[2],l)
    j=json.load(open(base+'.json')); im=Image.open(base+'.png').convert('RGBA'); r={}
    for f in j['frames']:
        a=f['frame']; r[int(f['filename'])]=im.crop((a['x'],a['y'],a['x']+a['w'],a['y']+a['h']))
    return r
# sides on which these tiles are only cut off at the end of a map
CUT={1:'12RTL 926R 922RTLB',2:'105RT 14B 48B 96T 97T 17B 77R 81R 72R',3:'630BRL 606R',4:'184B',5:'307LR 310L 518R 301R',
6:'110LT 89L',7:'118BRLT 363R 318T0',8:'121T 216T 188T 184BLRT',9:'158BRLT 157R 147R 155R',10:'51BRLT 52T 50T 219L 159L',
11:'33BRLT 52B 16R 6R 3LR 143T 144T 11R 31R 105LR',12:'152BRLT 18BRLT 26BRLT 16B 17BT 52T 151L 68LR 147L',13:'52BRLT 254BRL 66BRL 32RL 41RL 62R 240L 252R',14:'10BRLT 38L'}
import re
# parts of the original maps placed as a whole: x, y, width, height, tiles to leave out, tiles to change
ship={(674,82):557,(675,82):124,(676,82):125,(677,82):121,(673,82):-2,(676,78):107,(676,79):157}
for i in(694,695,696): ship[i,78]=107; ship[i,79]=157
ship[696,78]=547; ship[696,79]=554
pier=[512,82,523,528,505,506,507,520,521]
STAMPS={1:{'doorLeft':(9,73,2,2),'doorRight':(274,23,2,2)},
3:{'hill':(206,69,4,2),'stones':(231,74,4,1),'tree':(32,14,5,5)},
4:{'leaves':(172,20,4,2),'manyLeaves':(202,36,5,3),'podium':(32,51,4,3),'hollow':(13,72,4,4)},
5:{'clayHouse':(36,41,10,4),'clayTower':(48,38,8,10),'woodenHouse':(59,37,7,11,[299,300]),'woodenDoor':(117,41,7,11)},
6:{'largeHouse':(12,65,12,10,[22,27]),'redHouse':(112,57,11,9,[16,18,20,22,27])},
7:{'hut':(99,103,8,5),'hutPier':(99,103,10,8,[],{(108,y):-9 for y in range(103,107)})},
8:{'ship':(673,78,31,11,pier,ship),'stern':(673,78,6,11,pier,ship),'bow':(694,78,10,11,pier,ship),'sail':(33,67,18,3),'nest':(40,60,3,2),
'pier':(78,87,5,3,[184,188]),'crate':(44,77,3,3),'crates':(60,76,3,4)},
9:{'sail':(46,86,12,4),'wreck':(146,88,4,4)},
10:{'skull':(125,40,7,3),'jaw':(124,146,8,4),'boards':(313,112,7,1)}}
def cuts(l):
    s=set()
    for w in CUT[l].split():
        m=re.match(r'(\d+)([LRTB]+)$',w)
        if m: s|={(int(m[1]),c) for c in m[2]}
    return s
def kind(at,i,im):
    a=at[i] if 0<=i<len(at) else (1,0)
    m=(np.array(im)[:,:,3]>0).mean() if im is not None else 1
    if a[0]==1: k=a[1]; full=1
    else:
        _,o,n,x1,y1,x2,y2=a; k=n or o; ar=(x2-x1+1)*(y2-y1+1)/4096; full=ar if n else 1-ar
        if n and o: full=1
        if 4 in(n,o): k=4
        elif 3 in (n,o): k=3
    if k==3:return 'climb'
    if k==4:return 'death'
    if k in(1,2): return 'solid' if full>.97 else 'edge'
    return 'back' if m>.97 else 'fringe'
def lst(d): return ', '.join('%d, %d'%(t,n) for t,n in sorted(d.items(),key=lambda x:(-x[1],x[0])))
out=sys.argv[3]
for l in range(1,15):
    ps,at=load(sys.argv[1]%l); p=[p for p in ps if p.main][0]; a=atlas(l); C=cuts(l)
    H=defaultdict(Counter);V=defaultdict(Counter)
    for y in range(p.h):
        for x in range(p.w):
            t=p.t[y][x]
            for dx,dy,T,s,o in ((1,0,H,'R','L'),(0,1,V,'B','T')):
                X,Y=x+dx,y+dy
                if X<p.w and Y<p.h:
                    u=p.t[Y][X]
                    if t==u==-2: continue
                    if u==-2 and (t,s) in C or t==-2 and (u,o) in C: continue
                    T[t][u]+=1
    c=Counter(x for r in p.t for x in r)
    k=defaultdict(list)
    for t in sorted(c):
        if t>=0:k[kind(at,t,a.get(t))].append(t)
    f=open('%s/level%dtiles.lua'%(out,l),'w',newline='\n')
    f.write("-- Made from the original map by tools/brushes/claw.py: which tiles lie next to each other there, and how often.\n")
    f.write("-- -2 is an empty tile, -1 a filled one; -9 in stamps leaves what's on the map.\nreturn {\n    kinds = {\n")
    for n in sorted(k): f.write('        %s = { %s },\n'%(n,', '.join(map(str,k[n]))))
    f.write('    },\n')
    for n,T in (('right',H),('below',V)):
        f.write('    %s = {\n'%n)
        for t in sorted(T): f.write('        [%d] = { %s },\n'%(t,lst(T[t])))
        f.write('    },\n')
    if l in STAMPS:
        f.write('    stamps = {\n')
        for n,v in STAMPS[l].items():
            x,y,w,h=v[:4]; no=v[4] if len(v)>4 else []; ch=v[5] if len(v)>5 else {}
            f.write('        %s = {\n'%n)
            for j in range(y,y+h):
                r=[ch.get((i,j),-9 if p.t[j][i] in no else p.t[j][i]) for i in range(x,x+w)]
                f.write('            { %s },\n'%', '.join(str(-9 if t<0 else t) for t in r))
            f.write('        },\n')
        f.write('    },\n')
    f.write('}\n'); f.close()
