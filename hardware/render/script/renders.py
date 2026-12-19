import numpy as np, trimesh, pyvista as pv, os, sys
from rnd import pvm, plotter, add
import asm
OUT=sys.argv[1]; os.makedirs(OUT,exist_ok=True)
P=asm.parts
def world(k,extra=np.eye(4)):
    m,T,c=P[k]; return pvm(m, extra@T), c
LIDPARTS=['coperchio','staffa_oled','staffa_touch','oled','touch']
def screws(Tlid, pos, kind):
    out=[]
    for x,y,z in pos:
        s=(asm.screw_pan() if kind=='pan' else asm.screw_csk()).copy()
        A=np.eye(4); A[:3,3]=[x,y,z]
        if kind=='csk': A=A@np.diag([1,1,-1,1.]); 
        s.apply_transform(Tlid@A); out.append(pvm(s))
    return out
def tr(x=0,y=0,z=0): A=np.eye(4); A[:3,3]=[x,y,z]; return A
def text(p,s): p.add_text(s, position='upper_left', font_size=13, color='#333333', font='arial')
def shot(p,name,cam):
    p.camera_position=cam; p.screenshot(os.path.join(OUT,name)); p.close(); print('ok',name)
ALL=list(P)
# 1-2 assemblato
for name,cam,lab in [('assemblato_fronte.png',[(150,-260,170),(0,-4,18),(0,0,1)],'Montata: matrice a filo davanti, OLED e cuore sopra'),
                     ('assemblato_retro.png',[(-150,230,120),(0,-4,18),(0,0,1)],'Retro: USB-C del C3 (alimenta tutto)')]:
    p=plotter()
    for k in ALL: m,c=world(k); add(p,m,c)
    for s in screws(asm.LID,asm.SCREWS_LID,'csk'): add(p,s,'#2a2a2a')
    text(p,lab); shot(p,name,cam)
# 3 esploso
EX={'matrice':tr(0,-45,0),'coperchio':tr(0,0,95),'staffa_oled':tr(0,0,55),'staffa_touch':tr(0,0,55),'oled':tr(0,0,75),'touch':tr(0,0,75)}
for k in asm.C3: EX[k]=tr(0,0,30)
p=plotter((1800,1200))
for k in ALL: m,c=world(k,EX.get(k,np.eye(4))); add(p,m,c)
for s in screws(tr(0,0,95)@asm.LID,asm.SCREWS_LID,'csk'): add(p,s.translate((0,0,25)),'#2a2a2a')
for s in screws(tr(0,0,55)@asm.LID,asm.SCREWS_ST,'pan'): add(p,s.translate((0,0,-22)),'#2a2a2a')
lab=[((0,-60,22),'matrice MAX7219'),((0,8,45),'ESP32-C3 (semplificato)'),((-95,0,10),'corpo'),((-95,0,135),'coperchio'),
     ((-40,0,108),'OLED'),((38,0,108),'touch TTP223'),((-40,0,75),'staffa OLED'),((38,0,75),'staffa touch')]
p.add_point_labels(np.array([a for a,_ in lab],float),[b for _,b in lab],font_size=20,point_size=1,shape_opacity=0.75,always_visible=True,shape_color='white',text_color='#222222')
text(p,'Vista esplosa'); shot(p,'esploso.png',[(230,-330,260),(0,0,55),(0,0,1)])
# 4 interno senza coperchio
p=plotter()
for k in ['corpo','matrice']+asm.C3: m,c=world(k); add(p,m,c)
text(p,'Interno: matrice nella sede davanti, C3 sulla culla con la USB nel foro'); shot(p,'interno.png',[(95,-165,250),(0,0,8),(0,0,1)])
# 5 coperchio da sotto con staffe
p=plotter()
for k in LIDPARTS: m,c=world(k); add(p,m,c)
for s in screws(asm.LID,asm.SCREWS_ST,'pan'): add(p,s,'#2a2a2a')
text(p,'Sotto il coperchio: staffe avvitate (M3x6), OLED e touch a scatto'); shot(p,'coperchio_sotto.png',[(40,-120,-150),(0,-4,34),(0,0,1)])
# 6-8 sezioni
def darker(c,f=0.62):
    c=c.lstrip('#'); r,g,b=[int(c[i:i+2],16) for i in (0,2,4)]; return '#%02x%02x%02x'%(int(r*f),int(g*f),int(b*f))
def section(name,normal,origin,cam,lab,keys,zoom=1.0,focus=None):
    p=plotter(); n=np.array(normal,float); o=np.array(origin,float)
    meshes=[world(k) for k in keys]+[(s,'#2a2a2a') for s in screws(asm.LID,asm.SCREWS_ST,'pan')]
    for m,c in meshes:
        if m.is_manifold:
            cut=m.clip_closed_surface(normal=tuple(-n),origin=origin)
            if not cut.n_points: continue
            cut=cut.compute_normals(cell_normals=True,point_normals=False,auto_orient_normals=False)
            cn=cut.cell_data['Normals']; cc=cut.cell_centers().points
            cap=(np.abs(cn@n)>0.999)&(np.abs((cc-o)@n)<1e-3)
            if (~cap).any(): add(p,cut.extract_cells(np.where(~cap)[0]),c)
            if cap.any(): add(p,cut.extract_cells(np.where(cap)[0]),darker(c),lighting=False)
        else:
            cut=m.clip(normal=normal,origin=origin)
            if cut.n_points: add(p,cut,c)
        sl=m.slice(normal=normal,origin=origin)
        if sl.n_points: p.add_mesh(sl.translate(tuple(n*0.05)),color='#111111',line_width=2.5)
    text(p,lab); p.camera_position=cam; p.camera.parallel_projection=True; p.reset_camera_clipping_range()
    p.camera.parallel_scale=zoom; p.screenshot(os.path.join(OUT,name)); p.close(); print('ok',name)
section('sezione_matrice.png',(1,0,0),(20,0,0),[(300,-4,20),(20,-4,20),(0,0,1)],
        'Sezione: matrice tra corpo e barra del coperchio (denti nella fessura LED-scheda)',['corpo','coperchio','matrice']+asm.C3,26)
section('sezione_oled.png',(0,1,0),(0,0.5,0),[(-40,250,32),(-40,0,32),(0,0,1)],
        'Sezione OLED: linguette a scatto della staffa, colonnine e viti',['coperchio','staffa_oled','oled','corpo'],16)
section('sezione_touch.png',(1,0,0),(38.5,0,0),[(250,4,32),(38.5,4,32),(0,0,1)],
        'Sezione touch: TTP223 sotto il cuore (1,6 mm di PLA)',['coperchio','staffa_touch','touch','corpo'],11)
# 9 pezzi da stampare (orientamento di stampa)
for k,cam in [('corpo',[(150,-230,190),(0,-4,15),(0,0,1)]),('coperchio',[(150,-230,190),(0,-3,4),(0,0,1)]),
              ('staffa_oled',[(60,-90,80),(0,1,6),(0,0,1)]),('staffa_touch',[(45,-70,60),(0,0,6),(0,0,1)])]:
    p=plotter((1400,900)); m,c=P[k][0],P[k][2]; add(p,pvm(m),c)
    p.add_floor('-z',color='#dddddd',pad=0.4,offset=0.0)
    text(p,f'{k}.stl (come va sul piatto)'); shot(p,f'pezzo_{k}.png',cam)
