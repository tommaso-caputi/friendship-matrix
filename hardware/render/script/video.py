import numpy as np, trimesh, pyvista as pv, sys, math
from rnd import pvm, plotter, add
import asm
OUT=sys.argv[1]; FPS=30; SIZE=(1600,900)
P=asm.parts
def tr(x=0,y=0,z=0): A=np.eye(4); A[:3,3]=[x,y,z]; return A
def rot(axis,deg,c=(0,0,0)):
    R=np.eye(4); R[:3,:3]=trimesh.transformations.rotation_matrix(math.radians(deg),axis)[:3,:3]
    return tr(*c)@R@tr(*(-np.array(c,float)))
def ease(s): s=min(max(s,0),1); return s*s*(3-2*s)
def seg(t,a,b): return ease((t-a)/(b-a))
# ---- mesh locali ----
mx=pv.wrap(pvm(P['matrice'][0])).decimate_pro(0.85,preserve_topology=True)   # alleggerita per il video
LOC={}  # name -> (mesh in local frame, color, base transform)
LOC['corpo']=(pvm(P['corpo'][0]),P['corpo'][2],np.eye(4))
LOC['matrice']=(mx,P['matrice'][2],P['matrice'][1])
for k in asm.C3: LOC[k]=(pvm(P[k][0]),P[k][2],np.eye(4))
# pezzi del coperchio: trasformazioni nel frame del coperchio (coperchio.stl)
Linv=np.linalg.inv(asm.LID)
for k in ['coperchio','staffa_oled','staffa_touch','oled','touch']:
    m,T,c=P[k]; LOC[k]=(pvm(m),c,Linv@T)   # frame coperchio
SCR=[]
for i,(x,y,z) in enumerate(asm.SCREWS_ST):
    LOC[f'vs{i}']=(pvm(asm.screw_pan()),'#2a2a2a',tr(x,y,z)@np.diag([1,1,1,1.])); SCR.append(f'vs{i}')
LIDS=[]
for i,(x,y,z) in enumerate(asm.SCREWS_LID):
    LOC[f'vc{i}']=(pvm(asm.screw_csk()),'#2a2a2a',None); LIDS.append(f'vc{i}')
# posizioni delle viti coperchio nel frame corpo (testa a z 40.8, punta verso -z)
LIDSCR_W=[trimesh.transform_points([p],asm.LID)[0] for p in asm.SCREWS_LID]
# coperchio girato accanto al corpo
SIDE=tr(1.41,95,0)
cl=np.array([-1.41,-2.95,1.2])   # centro circa del coperchio nel suo frame
p0=SIDE[:3,3]+cl
p1=asm.LID[:3,3]+asm.LID[:3,:3]@cl
# ---- timeline (secondi) ----
STEPS=[  # (inizio, fine, didascalia)
 (0,3,'Friendship matrix: come si monta'),
 (3,8,'1. La matrice si cala dall\'alto nella sede davanti\n    (i denti entrano nella fessura tra LED e scheda)'),
 (8,12.5,'2. L\'ESP32-C3, con la USB in giù, entra inclinato\n    nella culla: la USB-C nel foro sul retro'),
 (12.5,15,'3. Il coperchio, girato: sotto vanno le due staffe'),
 (15,21,'4. L\'OLED entra a scatto nella staffa,\n    poi la staffa si avvita sotto il coperchio (2 viti M3x6)'),
 (21,27,'5. Lo stesso per il touch TTP223, che finisce sotto il cuore'),
 (27,32.5,'6. Si gira il coperchio e si chiude:\n    la barra davanti tiene ferma la matrice'),
 (32.5,36,'7. Quattro viti M3x8 svasate'),
 (36,46,'Fatto!'),
]
TOTAL=46
def scene(t):
    W={}; vis={}
    W['corpo']=np.eye(4)
    # matrice
    s=seg(t,3.3,6.8); W['matrice']=tr(0,0,60*(1-s))@P['matrice'][1]; vis['matrice']=t>=3
    # C3: inclinato 8 gradi, scende e poi si raddrizza scivolando verso il retro
    s1=seg(t,8.3,10.6); s2=seg(t,10.6,12)
    A=tr(0,-6*(1-s2),45*(1-s1))@rot((1,0,0),8*(1-s2),(0,asm.YB,asm.PCB[0]))
    for k in asm.C3: W[k]=A; vis[k]=t>=8
    # coperchio: accanto, poi si gira
    sf=seg(t,27.3,31.5); ang=180*sf
    lift=70*math.sin(math.pi*sf)
    pos=p0+(p1-p0)*sf+np.array([0,0,lift])
    LIDW=tr(*pos)@rot((1,0,0),ang)@tr(*(-cl))
    vis['coperchio']=t>=12.5
    W['coperchio']=LIDW@LOC['coperchio'][2]
    # staffe e componenti (nel frame del coperchio, lato interno verso +z)
    def sub(stf,comp,ta,screws):
        hover=40; sm=seg(t,ta,ta+1.6)        # componente sale nella staffa
        sd=seg(t,ta+2.0,ta+3.4)               # staffa+componente scendono sulle colonnine
        st=tr(0,0,hover*(1-sd)); cm=st@tr(0,0,-25*(1-sm))
        W[stf]=LIDW@st@LOC[stf][2]; W[comp]=LIDW@cm@LOC[comp][2]
        vis[stf]=vis[comp]=t>=ta-0.3
        for k in screws:
            sv=seg(t,ta+3.6,ta+5.0)
            W[k]=LIDW@LOC[k][2]@tr(0,0,25*(1-sv))@rot((0,0,1),-720*sv); vis[k]=t>=ta+3.4
    sub('staffa_oled','oled',15.2,SCR[:2]); sub('staffa_touch','touch',21.2,SCR[2:])
    # viti del coperchio
    for k,p in zip(LIDS,LIDSCR_W):
        sv=seg(t,32.7,35.2); W[k]=tr(p[0],p[1],p[2]+30*(1-sv))@rot((0,0,1),-900*sv); vis[k]=t>=32.5
    return W,vis
def camera(t):
    # posizioni chiave (pos, focus)
    K=[(0,(170,-300,200),(0,0,10)),(3,(150,-280,220),(0,-5,15)),(8,(120,-170,210),(0,0,8)),(12.5,(120,-200,230),(0,0,8)),
       (14,(150,-140,240),(0,60,10)),(27,(150,-140,240),(0,60,10)),(32.5,(150,-260,220),(0,-4,20)),(36,(150,-260,200),(0,-4,18))]
    if t>=36:
        a=math.radians(360*ease((t-36)/9.5)); r=math.hypot(150,260); b=math.atan2(-260,150)+a
        return [(r*math.cos(b),r*math.sin(b),170),(0,-4,18),(0,0,1)]
    for (ta,pa,fa),(tb,pb,fb) in zip(K,K[1:]):
        if ta<=t<=tb:
            s=ease((t-ta)/(tb-ta)); return [tuple(np.array(pa)+(np.array(pb)-np.array(pa))*s),tuple(np.array(fa)+(np.array(fb)-np.array(fa))*s),(0,0,1)]
    return [K[-1][1],K[-1][2],(0,0,1)]
pl=pv.Plotter(off_screen=True,window_size=SIZE,lighting='three lights')
pl.set_background('#f4f1ec',top='#ffffff'); pl.enable_anti_aliasing('msaa',multi_samples=8)
ACT={k:add(pl,m,c) for k,(m,c,_) in LOC.items()}
txt=pl.add_text(' ',position=(28,SIZE[1]-95),font_size=20,color='#333333')
pl.open_movie(OUT,framerate=FPS,quality=9)
N=int(TOTAL*FPS)
for f in range(N):
    t=f/FPS; W,vis=scene(t)
    for k,a in ACT.items():
        a.visibility=vis.get(k,True)
        if k in W: a.user_matrix=W[k]
    cap=[c for a,b,c in STEPS if a<=t<b]; txt.input=cap[0] if cap else ' '
    pl.camera_position=camera(t); pl.reset_camera_clipping_range()
    pl.render(); pl.write_frame()
    if f%150==0: print('frame',f,'/',N,flush=True)
pl.close(); print('ok',OUT)
