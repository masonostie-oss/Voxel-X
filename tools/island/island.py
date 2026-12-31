"""Voxel X 1.9.9 tutorial island, laid out block by block. Coordinates: X 0..111 west to east, Z 0..111 north to south
(world x = X - 48, z = Z - 48), y is the game's height. The hall's middle is X 56, Z 52. The sea's top block is y 75."""
import numpy as np, math
N=112; Y0=56; YN=48                                    # y 56..103
CX,CZ=56,52; F=80                                      # the hall's middle; the floor block's y (you stand at 81)
V=np.zeros((YN,N,N),np.uint16)                         # [y][z][x] -> palette
PAL=['air']; IDX={'air':0}
signs=[]; chests=[]; furnaces=[]; mobs=[]; stops=[]; secrets=[]
def norm(n):
    if n[:8] not in('powered_','lever[fa','stone_bu'):
     for a in(',powered=false',',lit=false',',half=bottom'): n=n.replace(a,'')
    return {'sign[rotation=0]':'sign[rotation=south]','sign[rotation=4]':'sign[rotation=west]','sign[rotation=8]':'sign[rotation=north]','sign[rotation=12]':'sign[rotation=east]'}.get(n,n)
def pid(n):
    n=norm(n)
    if n not in IDX: IDX[n]=len(PAL); PAL.append(n)
    return IDX[n]
def put(x,y,z,n):
    if 0<=x<N and 0<=z<N and Y0<=y<Y0+YN: V[y-Y0,z,x]=pid(n)
def get(x,y,z): return PAL[V[y-Y0,z,x]]
def box(x0,x1,y0,y1,z0,z1,n):
    for y in range(y0,y1+1):
        for z in range(z0,z1+1):
            for x in range(x0,x1+1): put(x,y,z,n)
def h01(x,z,s=0):
    v=(x*374761393+z*668265263+s*982451653)&0xffffffff; v=((v^(v>>13))*1274126177)&0xffffffff; return ((v^(v>>16))&0xffff)/65535.
def smooth(x,z,c,s):
    fx,fz=x/c,z/c; ix,iz=math.floor(fx),math.floor(fz); u,v=fx-ix,fz-iz; u=u*u*(3-2*u); v=v*v*(3-2*v)
    a=h01(ix,iz,s)*(1-u)+h01(ix+1,iz,s)*u; b=h01(ix,iz+1,s)*(1-u)+h01(ix+1,iz+1,s)*u; return a*(1-v)+b*v
def clamp(v,a,b): return max(a,min(b,v))

# ------------------------------------------------------------ the land
H=np.zeros((N,N),int); ROCK=np.zeros((N,N),bool)
for z in range(N):
    for x in range(N):
        d=math.hypot(x-56,z-57); a=math.atan2(z-57,x-56)
        shore=49+3*(smooth(x+300,z+300,11,1)-.5)*2+2*math.sin(3*a+1)
        inland=shore-d
        inland=min(inland,math.hypot((x-55)/1.25,z-9)-14.5+2*(smooth(x,z,6,9)-.5))      # the cove in the north
        inland=min(inland,math.hypot(x-110,z-62)-9)                 # a nick in the shore for the dock
        if inland<0: h=74+inland*.55
        elif inland<3: h=76
        elif inland<8: h=77
        else: h=78+(1 if smooth(x+50,z+90,13,3)>.62 else 0)
        # the low hill the building stands on
        dx=max(31-x,x-81,0); dz=max(29-z,z-72,0); e=math.hypot(dx,dz)
        if inland>=1 and e<9: h=max(h,F-int(e/3+.34)) if e>0 else F
        # the cliff in the north west
        c=math.hypot((x-20)/1.12,z-28)+3*(smooth(x+9,z+70,5,5)-.5)
        if c<19 and inland>1:
            up=((20-x)*.55+(28-z)*.85)/10                       # -1.4 at the south east foot, 1.4 at the back
            c0=math.hypot((x-20)/1.12,z-28); y=78
            while y<93:
                rad=15.2-(y-78)*(.50-.10*up)+4.5*(smooth(x+y*.7,z-y*.5,4,20+y//3)-.5)+2.2*(smooth(x,z,2,40+y)-.5)
                if c0>rad: break
                y+=1
            if y>79: h=max(h,y); ROCK[z,x]=True
        H[z,x]=int(clamp(math.floor(h+.5) if inland<0 else h,62,100))
POND=(43,90,6.2)
for z in range(N):
    for x in range(N):
        d=math.hypot(x-POND[0],(z-POND[1])*1.2)+(smooth(x,z,4,7)-.5)*1.5
        if d<POND[2]: H[z,x]=min(H[z,x],75-int(clamp((POND[2]-d)*.8,0,3))-1)
        elif d<POND[2]+2: H[z,x]=min(H[z,x],76)
        elif d<POND[2]+4: H[z,x]=min(H[z,x],77)
for z in range(N):
    for x in range(N):
        h=H[z,x]
        for y in range(Y0,h+1):
            top=h-y
            if ROCK[z,x]:
                n='stone' if top>0 or h>88 or h01(x,z,4)<.35 else 'grass_block'
                if top and h01(x*3+y,z*5-y,6)<.10: n='andesite'
            elif h<=74: n='sand' if top<3 else 'stone'
            elif h==76 and top<3: n='sand'
            else: n='grass_block' if top==0 else 'dirt' if top<4 else 'stone'
            put(x,y,z,n)
        for y in range(h+1,76): put(x,y,z,'water')
def ground(x,z):
    y=Y0+YN-1
    while y>Y0 and get(x,y,z) in('air',): y-=1
    return y

# ------------------------------------------------------------ paths
def path(pts,w=1,n='dirt_path'):
    for (x0,z0),(x1,z1) in zip(pts,pts[1:]):
        k=max(abs(x1-x0),abs(z1-z0),1)*2
        for i in range(k+1):
            px,pz=x0+(x1-x0)*i/k,z0+(z1-z0)*i/k
            for a in range(-3,4):
                for b in range(-3,4):
                    X,Z=round(px)+a,round(pz)+b
                    if math.hypot(X-px,Z-pz)<=w+.25+.3*h01(X,Z,2) and 0<=X<N and 0<=Z<N and H[Z,X]>=76 and get(X,H[Z,X],Z) in('grass_block','sand'):
                        put(X,H[Z,X],Z,n if get(X,H[Z,X],Z)=='grass_block' else 'gravel')
def column(x,z,h):                                     # set one place of grass land to a height
    if ROCK[z,x] or H[z,x]<76: return
    for y in range(min(h,H[z,x])-3,max(h,H[z,x])+1): put(x,y,z,'air' if y>h else 'grass_block' if y==h else 'dirt')
    H[z,x]=h
GRADED={}
def regrade(pts,w=1.4):                                # the land under a path: as high on one side as on the other
    line=[]
    for (x0,z0),(x1,z1) in zip(pts,pts[1:]):
        k=max(abs(x1-x0),abs(z1-z0),1)
        line+=[(x0+(x1-x0)*i/k,z0+(z1-z0)*i/k) for i in range(k)]
    line.append(pts[-1])
    hs=[GRADED.get((round(x),round(z)),int(H[round(z),round(x)])) for x,z in line]
    lv=list(hs)
    for i in range(1,len(lv)): lv[i]=max(min(lv[i],lv[i-1]+1),lv[i-1]-1)
    for i in range(1,len(lv)-1):
        if lv[i-1]==lv[i+1]!=lv[i]: lv[i]=lv[i-1]
    for x in range(int(min(p[0] for p in line))-5,int(max(p[0] for p in line))+6):
        for z in range(int(min(p[1] for p in line))-5,int(max(p[1] for p in line))+6):
            if not(0<=x<N and 0<=z<N) or (x,z) in GRADED: continue
            d,i=min((math.hypot(x-a,z-b),i) for i,(a,b) in enumerate(line))
            if d<=w+1.1: column(x,z,lv[i]); GRADED[x,z]=lv[i]
            elif d<=w+3 and abs(H[z,x]-lv[i])>1: column(x,z,lv[i]+(1 if H[z,x]>lv[i] else -1))
def steps(pts,w=1.4):                                  # stairs where a path goes up a block, so you walk it without a jump
    for (x0,z0),(x1,z1) in zip(pts,pts[1:]):
        ax=abs(x1-x0)>abs(z1-z0)
        for x in range(min(x0,x1)-3,max(x0,x1)+4):
            for z in range(min(z0,z1)-3,max(z0,z1)+4):
                if not(1<=x<N-1 and 1<=z<N-1) or (x,z) not in GRADED or get(x,H[z,x]+1,z)!='air': continue
                for a,b,f in(((1,0,'east'),(-1,0,'west')) if ax else ((0,1,'south'),(0,-1,'north'))):
                    if H[z+b,x+a]==H[z,x]+1 and get(x+a,H[z+b,x+a],z+b)=='dirt_path': put(x,H[z,x]+1,z,'cobblestone_stairs[facing=%s,half=bottom]'%f); break
WAYS=[([(56,60),(56,76)],1.4),([(56,75),(44,74),(29,72)],1),([(56,75),(68,77),(72,81)],1),([(56,75),(57,86)],1),([(69,77),(79,80)],1),([(71,81),(66,85),(60,86)],1),
      ([(33,64),(27,66)],1),([(33,40),(30,40)],1),([(30,41),(29,52),(28,64),(28,71)],1),([(62,87),(65,90),(64,95)],1)]
for p,w in WAYS: regrade(p,w)
for x in range(52,61):                                 # the crossroads, a round place
    for z in range(71,80):
        if math.hypot(x-56,z-75)<=3.4: column(x,z,GRADED[56,75])
path([(56,60),(56,76)],1.4)
for p,w in WAYS[1:]: path(p,w)                          # to the wood, the field, the shed, the pen, and on from one to the next
for x in range(52,61):
    for z in range(71,80):
        if math.hypot(x-56,z-75)<=2.9: put(x,H[z,x],z,'dirt_path')
for p,w in WAYS: steps(p,w)

# ------------------------------------------------------------ the building
W='calcite'; TR='polished_diorite'; FL='smooth_stone'; RF='deepslate_tiles'; LT='lamp'
def clear(x0,x1,z0,z1,y0,y1): box(x0,x1,y0,y1,z0,z1,'air')
box(32,80,F-3,F-1,33,71,'stone')
def room(x0,x1,z0,z1,col,floor):
    box(x0,x1,F,F,z0,z1,floor); clear(x0,x1,z0,z1,F+1,F+7)
    for y in range(F+1,F+6):
        for x in range(x0,x1+1):
            for z in range(z0,z1+1):
                if x in(x0,x1) or z in(z0,z1): put(x,y,z,'stone_bricks' if y==F+1 else W if y!=F+4 else col)
    for (x,z) in((x0,z0),(x0,z1),(x1,z0),(x1,z1)):
        for y in range(F+1,F+6): put(x,y,z,TR)
    box(x0,x1,F+6,F+6,z0,z1,RF)
    box(x0+3,x1-3,F+6,F+6,z0+3,z1-3,'glass')           # the skylight
WX0,WX1=34,45; EX0,EX1=67,78; NZ0,NZ1=35,45; SZ0,SZ1=59,69
room(WX0,WX1,NZ0,NZ1,'red_wool','polished_deepslate')
room(WX0,WX1,SZ0,SZ1,'green_wool','birch_planks')
room(EX0,EX1,NZ0,NZ1,'blue_wool','smooth_stone')
room(EX0,EX1,SZ0,SZ1,'purple_wool','spruce_planks')
for (x0,x1) in((41,49),(63,71)):                       # the four passages, which bend
    for zc in(47,57):
        box(x0,x1,F,F,zc-2,zc+2,FL)
        for y in range(F+1,F+4):
            for x in range(x0,x1+1):
                for z in range(zc-2,zc+3):
                    edge=z in(zc-2,zc+2) or x==(x0 if x0==41 else x1)
                    put(x,y,z,('stone_bricks' if y==F+1 else W) if edge else 'air')
        box(x0,x1,F+4,F+4,zc-2,zc+2,RF)
R2=lambda x,z:math.hypot(x-CX,z-CZ)
for z in range(CZ-10,CZ+11):
    for x in range(CX-10,CX+11):
        r=R2(x,z)
        if r>9.5: continue
        for y in range(F+1,F+13): put(x,y,z,'air')
        put(x,F,z,FL)
        if r>8.5:
            for y in range(F+1,F+10): put(x,y,z,W if y not in(F+5,) else TR)
            put(x,F+10,z,TR)
        else:
            if r>5.5: put(x,F+5,z,'birch_planks')       # the gallery's floor
            put(x,F+10,z,'glass' if r<=7.5 else TR)
            if r<=7.5 and (x==CX or z==CZ): put(x,F+10,z,TR)
        if 5.5<r<=6.5: put(x,F+6,z,TR)
        # the sunken start: a step up on every side, so you jump once to get out
        if r<=4.5:
            put(x,F,z,'air'); put(x,F-1,z,FL)
            q=('red_wool' if z<CZ else 'green_wool') if x<CX else ('blue_wool' if z<CZ else 'purple_wool')
            if 1.5<r<=3.2: put(x,F-1,z,q if x!=CX and z!=CZ else 'polished_deepslate')
            elif r<=1.5: put(x,F-1,z,'polished_deepslate')
            elif r<=4.5: put(x,F-1,z,'tinted_glass'); put(x,F-2,z,'coal_block')   # the ring: its glass turns to lamps when every secret is found (core/island.c)
for zc in(47,57):                                      # passages open into the hall and into their rooms
    for y in range(F+1,F+4):
        for z in(zc-1,zc,zc+1):
            for x in range(42,50): put(x,y,z,'air')
            for x in range(63,71): put(x,y,z,'air')
            for x in(49,48,63,64): put(x,y,z,'air')
for (x0,z) in((42,45),(68,45),(42,59),(68,59)):
    for x in range(x0,x0+3):
        for y in range(F+1,F+4): put(x,y,z,'air')
for zc,cw,ce,dz in((47,'red_wool','blue_wool',-1),(57,'green_wool','purple_wool',1)):
    for x in range(43,51): put(x,F,zc,cw)
    for x in range(62,70): put(x,F,zc,ce)
    for z in(zc+dz,zc+2*dz): put(43,F,z,cw); put(69,F,z,ce)
    for z in(zc-1,zc,zc+1):
        for x,n in((47,cw),(48,cw),(49,cw),(63,ce),(64,ce),(65,ce)):
            if get(x,F+4,z) in(W,TR): put(x,F+4,z,n)
# front door (south): two doors with glass beside them; the big doors (north): four iron doors under tall glass
for x in range(53,60):
    for y in range(F+1,F+5): put(x,y,CZ+9,'glass' if 54<=x<=58 else get(x,y,CZ+9))
for x in(55,56,57):
    for y in range(F+1,F+4): put(x,y,CZ+9,'air')
for x in range(54,59):
    put(x,F+5,CZ+9,TR)
    for y in range(F+6,F+9): put(x,y,CZ+9,'glass'); put(x,y,CZ-9,'glass')
for x in(54,55,57,58):
    for y,hf in((F+1,'lower'),(F+2,'upper')): put(x,y,CZ-9,'iron_door[facing=north,half=%s,open=false,powered=false]'%hf)   # shut until every stop is done (core/island.c)
put(56,F+1,CZ-9,TR); put(56,F+2,CZ-9,TR)
for x in range(54,59):
    for y in(F+3,F+4): put(x,y,CZ-9,'glass')
for x,n in((54,'green_wool'),(55,'red_wool'),(57,'blue_wool'),(58,'purple_wool')): put(x,F+5,CZ+9,n); put(x,F+5,CZ-9,n)
put(56,F+5,CZ-9,TR)
# two pipes of running water beside the big doors, behind glass, and one of lava in the Forge
for x in(51,61):
    for y in range(F+1,F+10): put(x,y,CZ-8,'water[level=8]' if y<F+9 else 'water'); put(x,y,CZ-7,'glass') if y<F+5 or y>F+5 else None
    for y in range(F+1,F+10):
        for xx,zz in((x-1,CZ-8),(x+1,CZ-8),(x,CZ-9)): put(xx,y,zz,W)
    put(x,F,CZ-8,LT); put(x,F+5,CZ-7,'birch_planks'); put(x,F+10,CZ-8,TR)
# the stair to the gallery, along the east wall, and the cat's room under it
for i,z in enumerate((55,54,53,52,51)):
    for x in(62,63):
        for y in range(F+1,F+1+i): put(x,y,z,W)
        put(x,F+1+i,z,'polished_diorite_stairs[facing=north,half=bottom]')
        for y in range(F+2+i,F+10): put(x,y,z,'air')
for x in(61,):
    for z in(51,52,53,54,55): put(x,F+6,z,TR); 
put(62,F+6,56,TR); put(63,F+6,56,TR)
put(62,F+1,52,'air'); put(63,F+1,52,'white_wool'); put(62,F+1,51,'air'); put(63,F+1,51,'air'); put(62,F+2,51,'air'); put(63,F+2,51,'torch[facing=up]') if False else None
put(61,F+1,51,W); put(61,F+1,52,'trapdoor[facing=west,open=false,powered=false]'); put(61,F+1,53,W); put(61,F+1,54,W); put(61,F+2,51,W);put(61,F+2,52,W);put(61,F+2,53,W);put(61,F+3,51,W);put(61,F+3,52,W); put(61,F+4,51,W)
for y in(F+1,F+2,F+3,F+4): put(61,y,50,'air')
chests.append((63,F+1,51,'west','Cat')); put(63,F+1,51,'chest[facing=west]')
# lamps
for a in range(8):
    x,z=round(CX+7*math.sin((a+.5)*math.pi/4)),round(CZ+7*math.cos((a+.5)*math.pi/4))
    if get(x,F+5,z)=='birch_planks': put(x,F+5,z,LT)
for x,z in((CX,CZ-4),(CX,CZ+4),(CX-4,CZ),(CX+4,CZ)): put(x,F+10,z,LT)
for x,z in((52,45),(60,45),(48,50),(48,54),(64,49),(64,57),(52,59),(60,59)):
    if R2(x,z)>8.5: put(x,F+3,z,LT); put(x,F+8,z,LT)
for x0,x1,z0,z1 in((WX0,WX1,NZ0,NZ1),(WX0,WX1,SZ0,SZ1),(EX0,EX1,NZ0,NZ1),(EX0,EX1,SZ0,SZ1)):
    for x,z in((x0+2,z0),(x1-2,z0),(x0+2,z1),(x1-2,z1)): 
        if get(x,F+4,z)!='air': put(x,F+4,z,LT)
for x in(41,71): 
    for zc in(47,57): put(x,F+2,zc,LT)
# windows
for z in(38,42): 
    for y in(F+2,F+3): put(WX0,y,z,'glass'); put(EX1,y,z,'glass'); put(EX1,y,z+1,'glass')
for z in(61,67):
    for y in(F+2,F+3): put(WX0,y,z,'glass'); put(EX1,y,z,'glass')
for x in(37,38,70,71,74,75):
    for y in(F+2,F+3): put(x,y,NZ0 if x>60 else SZ1,'glass')
for x in(70,71,74,75):
    for y in(F+2,F+3): put(x,y,SZ1,'glass')
# outer doors
def door(x,z,f,wood='spruce'):
    for y,hf in((F+1,'lower'),(F+2,'upper')): put(x,y,z,'%s_door[facing=%s,half=%s,open=false,powered=false]'%(wood,f,hf))
door(WX0,40,'west'); door(WX0,64,'west')

# ------------------------------------------------------------ the wings' rooms
def chest(x,y,z,f,name): put(x,y,z,'chest[facing=%s]'%f); chests.append((x,y,z,f,name))
def sign(x,y,z,f,key,wood=''): put(x,y,z,'%swall_sign[facing=%s]'%(wood,f)); signs.append((x,y,z,f,key))
def post(x,z,rot,key):
    y=int(H[z,x])+1 if get(x,H[z,x],z)!='air' and get(x,H[z,x]+1,z) in('air','tall_grass','fern') else ground(x,z)+1
    put(x,y,z,'sign[rotation=%d]'%rot); signs.append((x,y,z,rot,key))
# Bench
for z,n in((63,'birch_planks'),(64,'crafting_table'),(65,'crafting_table'),(66,'birch_planks')): put(44,F+1,z,n)     # straight ahead as you come in from the wood
sign(44,F+2,64,'west','S3')
chest(44,F+1,62,'west','Bench'); None
for z in(66,67,68): put(35,F+1,z,'bookshelf'); put(35,F+2,z,'bookshelf') if z!=67 else None
for x in(41,42,43): put(x,F+1,68,'grass_block'); put(x,F+2,68,('poppy','cornflower','oxeye_daisy')[x-41])
put(35,F+1,60,'oak_log[axis=y]'); put(35,F+2,60,'oak_log[axis=y]'); put(36,F+1,60,'birch_log[axis=y]')
# Forge
for x in(36,37,38): put(x,F+1,36,'furnace[facing=south,lit=false]'); furnaces.append((x,F+1,36))
for x in(35,36,38,39):
    for y in range(F+1 if x in(35,39) else F+2,F+6): put(x,y,36,'bricks')
for x in range(35,40):
    for y in(F+4,F+5): put(x,y,37,'bricks')
sign(38,F+2,37,'south','S6')
put(43,F+1,36,'crafting_table'); put(42,F+1,36,'iron_block'); chest(41,F+1,36,'south','Forge'); sign(42,F+2,36,'south','S7')
for y in range(F+1,F+6): put(44,y,42,'lava[level=8]'); put(43,y,42,'glass'); put(44,y,41,'glass'); put(44,y,43,'glass')
put(44,F+5,42,'lava')
box(36,38,F+6,F+10,35,37,'bricks')
for y in range(F+2,F+9): put(37,y,36,'ladder[facing=south]')
put(37,F+9,36,'wall_sign[facing=south]'); signs.append((37,F+9,36,'south','NOTE')); put(37,F+10,36,'stone_brick_slab[type=bottom]')
# Logic, behind glass until 2.1
for x in(68,69,70):
    for y in range(F+1,F+4): put(x,y,45,'glass')
sign(71,F+2,48,'west','LOGIC') if False else None
put(70,F+1,38,'copper_block'); put(70,F+2,38,'copper_block'); put(71,F+1,38,'copper_block'); put(74,F+1,41,'crafting_table')
for x,z in((73,38),(76,38),(73,42),(76,42)):
    for y in range(F+1,F+4): put(x,y,z,'spruce_fence')
box(73,76,F+4,F+4,38,42,'spruce_slab[type=bottom]')
for x,z in((69,41),(70,41),(70,42)): put(x,F+1,z,'oak_planks')
# Mobility: a cart on a short slope, out through the east wall and down to the dock
RZ=64
for y in(F+1,F+2,F+3):
    for z in(RZ-1,RZ,RZ+1): put(EX1,y,z,'air')
box(73,77,F+1,F+1,RZ,RZ,'stone_bricks'); 
box(72,72,F+1,F+1,RZ-1,RZ+1,'stone_bricks'); box(73,74,F+1,F+1,RZ-1,RZ-1,'stone_bricks'); put(71,F+1,RZ-1,'stone_brick_slab[type=bottom]')
put(75,F+1,RZ-1,'stone_brick_slab[type=bottom]')
prof={}                                                # the track's height by X: the rail's own y
def rail(x,y,s): 
    put(x,y,RZ,'rail[shape=%s]'%s); prof[x]=y
rail(73,F+2,'east_west'); rail(74,F+2,'east_west'); put(73,F+2,RZ,'powered_rail[shape=east_west,powered=false]'); put(72,F+2,RZ,'stone_bricks'); put(73,F+2,RZ-1,'stone_bricks'); put(73,F+3,RZ-1,'lever[facing=up,powered=false]')   # up where you can reach it over the cart's side
put(75,F+1,RZ,FL if False else 'stone_bricks'); 
put(75,F+1,RZ,'air'); rail(75,F+1,'ascending_west'); put(76,F+1,RZ,'air'); put(77,F+1,RZ,'air')
for x in range(76,82): rail(x,F+1,'east_west')
y=F+1
trk={82:1,83:1,86:1,89:1}
for x in range(82,103):
    if x in trk:
        y-=1; s='ascending_west'
    else: s='east_west'
    for yy in range(y+1,y+6): put(x,yy,RZ,'air')
    for zz in(RZ-1,RZ+1):
        for yy in range(y+1,y+5): 
            if get(x,yy,zz) in('grass_block','dirt','sand','stone','dirt_path'): put(x,yy,zz,'air')
        if get(x,y,zz) in('air','water'): pass
    put(x,y-1,RZ,'gravel' if get(x,y-1,RZ) not in('air','water') else 'spruce_planks')
    if get(x,y-1,RZ)=='spruce_planks' and x%4==0:
        for yy in range(int(H[RZ,x])+1,y-1): put(x,yy,RZ,'spruce_log[axis=y]')
    rail(x,y,s)
RAILEND=(102,y)
chest(69,F+1,68,'north','Mobility'); put(70,F+1,68,'crafting_table'); sign(72,F+2,63,'north','S11')
put(68,F+1,60,'bookshelf'); put(69,F+1,60,'bookshelf')
# the dock
box(98,105,76,76,61,66,'spruce_planks')
for x,z in((98,61),(105,61),(105,66),(98,66)):
    for yy in range(int(H[z,x])+1,76): put(x,yy,z,'spruce_log[axis=y]')
put(103,77,64,'spruce_log[axis=y]'); put(105,77,61,'spruce_fence'); put(105,78,61,LT); put(98,77,61,'spruce_fence')
# ------------------------------------------------------------ gallery: every wood, stone and wool, set in the wall
ring=sorted([(math.atan2(x-CX,-(z-CZ)),x,z) for z in range(CZ-10,CZ+11) for x in range(CX-10,CX+11) if 8.5<R2(x,z)<=9.5])
ex=[]
for a,x,z in ring:
    if any(R2(x+i,z+j)<=8.5 for i,j in((1,0),(-1,0),(0,1),(0,-1))) and abs(x-CX)>3 and not (x>60 and 50<=z<=56): ex.append((x,z))
SMP=['oak_planks','birch_planks','spruce_planks','jungle_planks','acacia_planks','dark_oak_planks','stone','granite','diorite','andesite','tuff','deepslate','sandstone','red_sandstone','calcite']+[c+'_wool' for c in('white','light_gray','gray','black','brown','red','orange','yellow','lime','green','cyan','light_blue','blue','purple','magenta','pink')]
SAMPLES=len(SMP); 
cells=[(x,F+7,z) for x,z in ex]
for (x,yy,z),n in zip(cells,SMP): put(x,yy,z,n)
for z in range(CZ-11,CZ+12):
    for x in range(CX-11,CX+12):
        if 9.5<R2(x,z)<=10.45 and get(x,F+7,z)=='air' and abs(x-CX)>3: put(x,F+7,z,TR)
EXN=len(ex)
# the painting room: over the west passages. The picture hangs on two loose planks
box(40,47,F+4,F+4,49,55,W); box(41,47,F+5,F+8,49,55,W); clear(42,46,50,54,F+5,F+7); box(42,46,F+4,F+4,50,54,'spruce_planks'); box(41,47,F+8,F+8,49,55,RF)
put(47,F+6,52,'oak_planks'); put(47,F+7,52,'oak_planks'); put(48,F+6,52,'painting[facing=east,art=1]') if False else None
for y in(F+5,F+6,F+7): put(47,y,52,'air')
put(47,F+5,52,W); put(47,F+6,52,'oak_planks'); put(47,F+7,52,'oak_planks')
put(42,F+6,52,'glass'); chest(42,F+5,50,'east','Painting'); put(46,F+5,50,'crafting_table'); put(42,F+5,54,'jukebox'); put(44,F+8,52,LT)
sec=lambda n,x,z,y,t:secrets.append((n,x,z,y,t))
sec('A',44,52,F+6,'The room behind the painting'); sec('B',62,52,F+1,"The cat's door"); sec('E',37,36,F+8,'The note in the pipes')
# the terrace, the big doors' view and the steps to the cove
box(47,65,F,F,34,42,FL)
for x in range(47,66):
    for z in range(34,43):
        if R2(x,z)<=9.5 and z>42: continue
        if get(x,F,z)==FL and (x+z)%6==0 and False: put(x,F,z,TR)
        for y in range(F+1,F+6):
            if get(x,y,z) in('grass_block','dirt','stone'): put(x,y,z,'air')
for x in range(47,66):
    if not 54<=x<=58: put(x,F+1,34,'stone_brick_wall') if x in(47,65,53,59) else put(x,F+1,34,'polished_diorite_slab[type=bottom]')
put(53,F+2,34,LT); put(59,F+2,34,LT)
y=F
for i,z in enumerate(range(33,24,-1)):
    y=max(F-(i//2)-(1 if i%2==0 else 0)+0,76) if False else max(F-i-1,75)
    for x in range(54,59):
        for yy in range(y+1,F+6): 
            if get(x,yy,z) not in('water',): put(x,yy,z,'air')
        if y>=76:
            put(x,y,z,'stone_brick_stairs[facing=south,half=bottom]')
            for yy in range(72,y): put(x,yy,z,'stone_bricks')
        else: put(x,76,z,'spruce_planks')
for x in range(53,60): 
    for z in(24,25,26,27): 
        if get(x,76,z) in('air','spruce_planks'): put(x,76,z,'spruce_planks')
        for yy in range(77,81): put(x,yy,z,'air')
for x,z in((53,24),(59,24)): 
    for yy in range(int(H[z,x])+1,76): put(x,yy,z,'spruce_log[axis=y]')
    put(x,77,z,'spruce_fence'); put(x,78,z,LT)
for x in(53,59):
    for z in range(24,34):
        g=int(H[z,x])
        if get(x,g,z) in('grass_block','dirt','stone'):
            for yy in range(76,g+1): put(x,yy,z,'stone_bricks')
# the harbour house, behind glass until 3.0
box(63,71,76,76,21,28,'spruce_planks'); clear(63,71,21,28,77,81)
for x in range(63,72):
    for z in range(21,29):
        e=x in(63,71) or z in(21,28)
        if e: 
            for y in(77,78,79): put(x,y,z,'glass' if (x==63 and 23<=z<=26) or (z==21 and 65<=x<=69) else W)
            put(x,80,z,'purple_wool' if False else TR)
        put(x,81,z,RF)
box(65,69,76,76,23,26,'water'); 
for x,z in((63,21),(71,21),(63,28),(71,28)):
    for yy in range(int(H[z,x])+1,76): put(x,yy,z,'spruce_log[axis=y]')
put(66,77,27,'oak_log[axis=x]'); put(67,77,27,'oak_log[axis=x]'); put(65,77,22,'white_wool'); put(68,79,22,LT)
box(60,62,76,76,25,26,'spruce_planks')

BUOYS=[]
for x,z in((109,50),(105,37),(98,24),(87,11),(74,7),(62,15)):
    for yy in range(int(H[z,x])+1,77): put(x,yy,z,'spruce_log[axis=y]')
    put(x,77,z,LT); BUOYS.append((x,z))
# the stone on the terrace, seen as the big doors open: your name, and the button that makes your own world
for x in(55,56,57):
    for y in(F+1,F+2): put(x,y,37,TR if x==56 else W)
    put(x,F+3,37,LT if x==56 else 'polished_diorite_slab[type=bottom]')
sign(55,F+2,38,'south','END'); sign(57,F+2,38,'south','ENDB'); BUTTON=(57,F+1,38); put(*BUTTON,'stone_button[facing=south,powered=false]')
sign(56,F+2,CZ-10,'north','DOOR'); sign(56,F+2,CZ-8,'south','DOORIN'); put(53,77,27,'sign[rotation=8]'); signs.append((53,77,27,8,'S11d'))   # for whoever comes by boat
sign(70,F+2,46,'south','LOGIC') if get(70,F+2,45)=='glass' and False else None
# ------------------------------------------------------------ the cliff's cave
def carve(x,y,z,r,ry=None):
    ry=ry or r
    for a in range(-6,7):
        for b in range(-6,7):
            for c in range(-6,7):
                if (a/r)**2+(b/ry)**2+(c/r)**2<=1 and get(x+a,y+b,z+c) not in('water',) and y+b>79: put(x+a,y+b,z+c,'air')
tun=[(32,81,38),(31,81,36),(30,81,33),(30,81,30),(28,81,27)]
for (a,b,c),(d,e,f) in zip(tun,tun[1:]):
    for i in range(5):
        t=i/5; carve(round(a+(d-a)*t),round(b+(e-b)*t),round(c+(f-c)*t),2.1,3.0)
carve(27,82,25,3.4,3.2)
def ore(pts,n):
    for x,y,z in pts:
        if get(x,y,z) in('stone','andesite','grass_block','dirt'): put(x,y,z,n)
def seam(cx,cy,cz,n,k,s):                               # ores that show: k stones beside open air, nearest first
    c=[]
    for z in range(cz-6,cz+7):
        for x in range(cx-6,cx+7):
            for y in range(max(cy-2,80),cy+4):
                if get(x,y,z) in('stone','andesite') and any(get(x+a,y+b,z+d)=='air' for a,b,d in((1,0,0),(-1,0,0),(0,1,0),(0,0,1),(0,0,-1))):
                    c.append((abs(x-cx)+abs(y-cy)*1.2+abs(z-cz)+h01(x,z+y*7,s),x,y,z))
    for _,x,y,z in sorted(c)[:k]: put(x,y,z,n)
seam(33,82,35,'copper_ore',7,1); seam(28,82,35,'coal_ore',6,2); seam(30,82,31,'coal_ore',6,3); seam(28,82,30,'copper_ore',6,4)
seam(26,82,23,'iron_ore',8,5); seam(29,83,24,'iron_ore',5,6)

# ------------------------------------------------------------ the trail up the cliff to the lookout: the cheapest way up, two wide
import heapq
TOP=(24,26,93)
def trail(start,goal):
    D=((1,0,'east'),(-1,0,'west'),(0,1,'south'),(0,-1,'north'))
    q=[(0,start,-1)]; best={(start,-1):0}; prev={}
    while q:
        c,(x,z,h),d=heapq.heappop(q)
        if c>best[(x,z,h),d]: continue
        if (x,z,h)==goal: break
        for i,(a,b,_) in enumerate(D):
            X,Z=x+a,z+b
            if not(8<=X<30 and 19<=Z<48) or (i^1)==d: continue
            if X>=26 and 26<Z<40: continue                       # the cave runs under there
            for u in(0,1):
                if u and d!=i: continue                              # a step only straight on
                g=int(H[Z,X]); 
                if g<76: continue
                k=c+1+(0.9*max(h+u-g,0)+0.5*max(g-h-u,0))*1.6+(1.5 if d not in(-1,i) else 0)
                s=((X,Z,h+u),i)
                if k<best.get(s,1e9): best[s]=k; prev[s]=((x,z,h),d); heapq.heappush(q,(k,(X,Z,h+u),i))
    s=min((b for b in best if b[0]==goal),key=lambda b:best[b]); out=[]
    while s in prev: out.append(s); s=prev[s]
    out.append(s); return [(p,D[d] if d>=0 else D[1]) for p,d in reversed(out)]
TRAIL=trail((28,43,int(H[43,28])),TOP)
TREAD={}                                               # each place of the trail: its height, and which way a stair there goes up
for k,((x,z,h),(a,b,f)) in enumerate(TRAIL):
    nx=TRAIL[k+1] if k+1<len(TRAIL) else None
    ff=nx[1][2] if nx and nx[0][2]>h else None
    TREAD[x,z]=(h,ff)
MAIN=set(TREAD)
for (x,z,h),(a,b,f) in TRAIL:                          # and the place beside it; at a turn the higher one counts
    if (x+b,z-a) not in MAIN: TREAD[x+b,z-a]=TREAD[x,z]
for (x,z),(h,ff) in TREAD.items():
    for y in range(min(int(H[z,x]),h-1),h): 
        if get(x,y,z) in('air','grass_block','dirt','water'): put(x,y,z,'stone')
    put(x,h,z,'cobblestone' if h01(x,z,31)<.6 else 'mossy_cobblestone')
    for y in range(h+1,h+5): put(x,y,z,'air')
    H[z,x]=h
for (x,z),(h,ff) in TREAD.items():
    if ff: put(x,h+1,z,'cobblestone_stairs[facing=%s,half=bottom]'%ff)
box(22,26,93,93,23,27,'spruce_planks')
for x in range(21,28):
    for z in range(22,29):
        for y in range(94,99): put(x,y,z,'air')
for x in range(22,27):
    for z in range(23,28): H[z,x]=93
for x in range(22,27):
    for z in range(23,28):
        if (x in(22,26) or z in(23,27)) and not (z==27 and x in(23,24,25)): put(x,94,z,'spruce_fence')
put(22,95,27,LT); put(22,94,27,'spruce_fence')
sign(35,F+10,36,'west','PEEK'); put(26,94,27,'air')    # the rail is open toward the chimney
put(26,95,25,'sign[rotation=4]'); signs.append((26,95,25,4,'LOOK'))      # on the rail, with the chimney behind it
put(27,81,42,'spruce_fence'); put(27,82,42,LT)          # the foot of the trail
# ------------------------------------------------------------ the wood
def tree(x,z,kind,h):
    g=H[z,x]
    if get(x,g,z)!='grass_block': return False
    lf,lg=kind+'_leaves',kind+'_log[axis=y]'
    for y in range(g+h-2,g+h+2):
        r=2 if y<g+h else 1
        for a in range(-r,r+1):
            for b in range(-r,r+1):
                if abs(a)==r and abs(b)==r and (y>=g+h or h01(x+a,z+b,y)<.5): continue
                if y==g+h+1 and abs(a)+abs(b)>1: continue
                if get(x+a,y,z+b)=='air': put(x+a,y,z+b,lf)
    for y in range(g+1,g+h+1): put(x,y,z,lg)
    put(x,g,z,'dirt'); return True
T=[(24,66),(25,71),(19,70),(26,74),(21,77),(15,66),(17,82),(26,82),(31,78),(22,88),(30,86),(12,74),(28,92),(17,60),(33,91),(35,82),(11,58),(23,95)]
ntree=sum(tree(x,z,'birch' if i%4==3 else 'oak',5+(i*7)%3) for i,(x,z) in enumerate(T))
for x,z,k in((70,29,'oak'),(83,30,'birch'),(88,38,'oak'),(92,46,'oak'),(88,97,'birch'),(96,82,'oak'),(76,101,'oak'),(48,100,'oak'),(42,30,'birch'),(90,54,'birch'),(49,79,'oak'),(42,81,'birch')): tree(x,z,k,5+(x%2))

# ------------------------------------------------------------ the meadow, the field and the pen
def level(x0,x1,z0,z1,y):
    for x in range(x0,x1+1):
        for z in range(z0,z1+1):
            for yy in range(y+1,y+5): put(x,yy,z,'air')
            for yy in range(y-3,y): put(x,yy,z,'dirt')
            put(x,y,z,'grass_block'); H[z,x]=y
level(68,76,83,90,78); level(80,92,76,86,78); level(52,66,85,95,78)
for x in range(69,76):
    for z in range(84,90): 
        put(x,78,z,'farmland[moisture=7]'); put(x,79,z,'wheat[age=%d]'%(7 if x<73 else (3,5,6)[x-73]))
for z in range(84,90): put(72,78,z,'water'); put(72,79,z,'air')
for x in range(81,92):
    for z in range(77,86):
        if x in(81,91) or z in(77,85): put(x,79,z,'fence')
put(81,79,81,'oak_fence_gate[facing=west,open=false,powered=false]')
mobs+= [('sheep',85,80),('sheep',88,83),('cow',84,83),('cow',88,79),('chicken',78,92),('chicken',80,90),('pig',86,82)]
post(72,83,8,'S8')
for p,w in WAYS[2:6]+WAYS[9:]: path(p,w)                 # again where the ground was made level
for i in range(60):
    x,z=int(60+36*h01(i,1,11)),int(74+26*h01(i,2,12))
    g=H[z,x]
    if get(x,g,z)=='grass_block' and get(x,g+1,z)=='air': put(x,g+1,z,('tall_grass','tall_grass','dandelion','oxeye_daisy','cornflower','poppy')[i%6])
for i in range(50):
    x,z=int(10+90*h01(i,3,13)),int(20+80*h01(i,4,14)); g=H[z,x]
    if get(x,g,z)=='grass_block' and get(x,g+1,z)=='air': put(x,g+1,z,('tall_grass','fern','tall_grass','dandelion')[i%4])
# ------------------------------------------------------------ the pond: a beach to walk out on, and stones to jump across
for z in range(80,100):
    for x in range(34,52):
        if H[z,x]==74 and any(H[z+b,x+a]>=76 for a,b in((1,0),(-1,0),(0,1),(0,-1))): put(x,75,z,'sand'); H[z,x]=75
for z in range(84,97):                                  # no wall between the beach and the shed's ground
    if H[z,51]==76 and H[z,52]==78: put(51,77,z,'grass_block'); H[z,51]=77
def stone(x0,x1,z0,z1,top,n='mossy_cobblestone'):
    for x in range(x0,x1+1):
        for z in range(z0,z1+1):
            for y in range(int(H[z,x])+1,top): put(x,y,z,'cobblestone')
            put(x,top,z,n)
STONES=[(46,46,87,88,76),(46,46,91,92,76),(42,43,93,94,76),(40,40,92,93,76),(40,40,89,90,77),(42,44,88,90,78)]   # a small gap, two wider ones, then up
for x0,x1,z0,z1,t in STONES: stone(x0,x1,z0,z1,t,'cobblestone' if t<78 else 'grass_block')
chest(43,79,89,'west','Pond'); put(44,79,88,'spruce_fence'); put(44,80,88,LT); put(44,79,90,'poppy'); put(42,79,88,'fern')
sec('F',43,89,79,'The chest in the pond')
# ------------------------------------------------------------ the shed: the north wall is missing
sx0,sx1,sz0,sz1=56,62,89,94; b=79
box(sx0,sx1,78,78,sz0,sz1,'spruce_planks'); clear(sx0,sx1,sz0,sz1,b,b+4)
for x in range(sx0,sx1+1):
    for z in range(sz0,sz1+1):
        if x in(sx0,sx1) or z==sz1:
            for y in range(b,b+3): put(x,y,z,'oak_planks')
for x in(sx0,sx1):
    for z in(sz0,sz1):
        for y in range(b,b+3): put(x,y,z,'oak_log[axis=y]')
for x in range(sx0,sx1+1): put(x,b+2,sz0,'oak_planks')   # the beam over the gap
box(sx0,sx1,b+3,b+3,sz0,sz1,'spruce_slab[type=bottom]'); 
put(59,b+1,sz1,'glass'); 
put(57,b,93,'bed[facing=west,part=foot]'); put(57,b,93,'bed[facing=east,part=foot]'); put(58,b,93,'bed[facing=east,part=head]')
chest(61,b,93,'west','Shed'); put(61,b,91,'torch[facing=up]'); put(61,b,92,'crafting_table')
sign(56,b+1,88,'north','S9'); sign(58,b+1,93,'north','S10'); 
put(59,79,85,'campfire'); put(59,78,85,'dirt'); put(59,77,85,'chest[facing=north]'); put(59,78,85,'gravel')
for x,z in((57,85),(61,85)): put(x,79,z,'oak_log[axis=z,placed=true]')
sec('D',59,85,79,'Under the campfire')
# ------------------------------------------------------------ the old cellar with the cage, 13 blocks from the bed
cx0,cx1,cz0,cz1=67,73,94,100; cf=73
box(cx0,cx1,cf,cf+5,cz0,cz1,'cobblestone')
for x in range(cx0,cx1+1):
    for z in range(cz0,cz1+1):
        for y in range(cf,cf+6):
            if h01(x*3+y,z*7+y,21)<.3: put(x,y,z,'mossy_cobblestone')
clear(cx0+1,cx1-1,cz0+1,cz1-1,cf+1,cf+3); put(71,cf+1,98,'spawner'); 
for x in range(cx0,cx1+1):
    for z in range(cz0,cz1+1):
        if H[z,x]>=78: put(x,78,z,'cobblestone' if h01(x,z,3)<.45 else 'grass_block'); put(x,77,z,'cobblestone')
        else: put(x,78,z,'mossy_cobblestone' if h01(x,z,3)<.5 else 'cobblestone')
for i in range(6):                                     # the steps up, to the north west
    x=66-i; y=cf+1+i
    for z in(97,98):
        for yy in range(y,min(y+4,84)): put(x,yy,z,'air')
        put(x,y-1,z,'cobblestone'); 
        if y<=79: put(x,y-1,z,'cobblestone')
        if i>0 and y<=79: put(x,y-1,z,'cobblestone_stairs[facing=west,half=bottom]')
    for z in(96,99):
        for yy in range(y-1,79):
            if get(x,yy,z) in('air','dirt','grass_block'): put(x,yy,z,'cobblestone')
for z in(97,98): 
    for y in(cf+1,cf+2): put(67,y,z,'air')
    put(66,cf,z,'cobblestone'); 
CELL=(71,cf+1,98)
post(63,96,8,'C10')
# ------------------------------------------------------------ signs outside
post(28,72,12,'S2'); post(29,40,0,'S4'); 
for y in(1,2): put(56,H[75,56]+y,75,'spruce_log[axis=y]')
sign(56,int(H[75,56])+2,74,'north','CROSS')
put(56,H[75,56]+3,75,LT)                                # the lamp you see from the front door
post(54,63,9,'ZOOM'); post(33,35,12,'S5') if False else None
put(100,77,63,'air')
sign(56,F+1,60,'south','S1') if False else None
put(103,78,64,'sign[rotation=4]'); signs.append((103,78,64,4,'S11b'))     # on the post the cart runs up to
put(48,F+1,49,'air'); put(56,F+1,59,'air')
put(60,F+1,59,W) if False else None
sign(56,F,56,'north','S1')                              # on the step you jump: read it, then do it
sign(67,F+2,46,'south','LOGIC'); sign(62,78,22,'west','HARBOR'); post(30,37,0,'S5')
CART=[(x,z) for x in range(107,111) for z in range(66,76) if H[z,x]==71][0]; secrets.append(('C',CART[0],CART[1],72,'The sunken cart')); mobs.append(('storage',CART[0],CART[1]))
chest(53,F+1,59,'north','Hall')
STOPS=[(1,56,58,F+1,'The hall'),(2,25,70,79,'The wood'),(3,38,63,F+1,'Bench'),(4,31,39,F,'The cliff'),(5,28,28,81,'The cave'),(6,38,39,F+1,'Forge'),(7,42,38,F+1,'Forge'),(8,78,85,79,'The meadow'),(9,59,87,79,'The shed'),(10,58,92,79,'The night'),(11,74,62,F+1,'Mobility')]
if __name__=='__main__':
    print('kinds',len(PAL),'samples',SAMPLES,'spots',EXN*2,'trees',ntree,'rail end',RAILEND,'land',int((H>=76).sum()),'of',N*N,'water pond ok',H[90,43])
    print('heights',H.min(),H.max(),'chests',[(c[4]) for c in chests],'ents signs',len(signs))
    cols=np.array([[len(set(V[:,z,x])) for x in range(N)] for z in range(N)])
