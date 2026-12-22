import trimesh, numpy as np
import os; H=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')+'/'
def L(f): return trimesh.load(H+f, force='mesh')
def T(rot_rows, t):
    M=np.eye(4); M[:3,:3]=np.array(rot_rows,float).T; M[:3,3]=t; return M
corpo=L('custodia/corpo.stl'); cop=L('custodia/coperchio.stl')
so=L('custodia/staffa_oled.stl'); st=L('custodia/staffa_touch.stl')
# frame di riferimento degli script (quello dei vecchi STL): corpo con il fronte a y -29.7,
# staffe con lo stesso angolo dei bound di prima (gli STL finali sono traslati)
corpo.apply_translation([0,-29.7-corpo.bounds[0,1],0])
so.apply_translation([-21.65-so.bounds[0,0],-14.57-so.bounds[0,1],0])
st.apply_translation([-15.5-st.bounds[0,0],-8.15-st.bounds[0,1],0])
oled=L('componenti/oled.stl'); touch=L('componenti/touch.stl'); mx=L('componenti/matrice.stl')
FLIP=[[1,0,0],[0,-1,0],[0,0,-1]]
# coperchio.stl -> corpo frame
tx=-(cop.bounds[0,0]+cop.bounds[1,0])/2; ty=corpo.bounds[0,1]+cop.bounds[1,1]
LID=T(FLIP,[tx,ty,40.8])
# sc1 world -> coperchio.stl frame: subtract (0,66,0) then (1.41,28.6) -> exact from bounds
SC1=np.eye(4); SC1[:3,3]=[cop.bounds[0,0]+82.4, -66+cop.bounds[0,1], 0]
def hole_xy(m, z, dmin, dmax):
    for zz in (z,1.5,2.5):   # il foro va cercato dove e' cilindrico (sotto c'e' lo svaso/smusso)
        h=_hole_xy(m,zz,dmin,dmax)
        if len(h)>=2: return h
    raise ValueError('fori della staffa non trovati')
def _hole_xy(m, z, dmin, dmax):
    sec=m.section(plane_origin=[0,0,z],plane_normal=[0,0,1]); p,_=sec.to_2D(to_2D=np.eye(4)); out=[]
    for poly in p.polygons_full:
        for ring in list(poly.interiors):
            xy=np.array(ring.coords); c=xy.mean(0); r=np.linalg.norm(xy-c,axis=1)
            if r.std()<0.08 and dmin<2*r.mean()<dmax: out.append(c)
    return np.array(sorted(out,key=lambda c:(c[0],c[1])))
boss=np.array([[-60.03,-9.0],[-22.7,-9.0],[24.51,-11.05],[49.84,-11.03]])  # fori pilota colonnine (sezioni z 4-11)
def place_staffa(m, occ):
    M=SC1@T(occ[0],occ[1]); h=hole_xy(m,0.5,3.0,3.6); hw=trimesh.transform_points(np.c_[h,np.full(len(h),1.5)],M)[:,:2]
    # nearest bosses
    d=np.array([boss[np.argmin(np.linalg.norm(boss-p,axis=1))]-p for p in hw]).mean(0)
    A=np.eye(4); A[:2,3]=d; return A@M, d
SO,dso=place_staffa(so,(FLIP,[-40,85.6,15.8])); ST,dst=place_staffa(st,(FLIP,[38.5,83.6,15.8]))
def shiftof(M):
    return M
OL=SC1@T([[1,0,0],[0,0,1],[0,-1,0]],[18.515,98.6,1.523])  # OLED riferito al vetro nel coperchio: non segue la staffa
TO=SC1@T(FLIP,[38.5,83.6,3.4]); TO[:2,3]+=dst
MX=T([[1,0,0],[0,0,1],[0,-1,0]],[0,corpo.bounds[0,1],20.4])
parts={  # name: (mesh, transform in corpo frame, color)
 'corpo':(corpo,np.eye(4),'#e8e4dc'),
 'coperchio':(cop,LID,'#e8e4dc'),
 'staffa_oled':(so,LID@SO,'#e59d4b'),'staffa_touch':(st,LID@ST,'#e59d4b'),
 'oled':(oled,LID@OL,'#358bc5'),'touch':(touch,LID@TO,'#36b18e'),
 'matrice':(mx,MX,'#b02020'),
}
if __name__=='__main__':
    print('boss',boss.round(2).tolist(),'dso',dso.round(2),'dst',dst.round(2))
    for k,(m,M,c) in parts.items():
        b=m.copy(); b.apply_transform(M); print(k, b.bounds.round(2).tolist())

# ---- ESP32-C3 Super Mini semplificato (manca il modello vero) ----
# montato con la USB verso il BASSO: connettore appoggiato al fondo (z 2.4), componenti sotto, pettini sopra
def box(x0,x1,y0,y1,z0,z1):
    b=trimesh.creation.box(extents=[x1-x0,y1-y0,z1-z0]); b.apply_translation([(x0+x1)/2,(y0+y1)/2,(z0+z1)/2]); return b
YB=19.1; FLOOR=2.4; PCB=(FLOOR+3.2,FLOOR+4.2)
c3_pcb=box(-9,9,YB-22.52,YB,*PCB)
c3_usb=box(-4.47,4.47,YB-5.3,YB+2,FLOOR,PCB[0])
c3_chip=trimesh.util.concatenate([box(-2.6,2.6,3,8.2,PCB[0]-0.9,PCB[0]), box(-1.5,1.5,-2.5,0.5,PCB[0]-0.8,PCB[0])])
hdr=[];pins=[]
for sx in (-7.62,7.62):
    hdr.append(box(sx-1.27,sx+1.27,YB-22.52+0.6,YB-22.52+0.6+20.32,PCB[1],PCB[1]+2.5))
    for i in range(8):
        y=YB-22.52+0.6+1.27+2.54*i; pins.append(box(sx-0.32,sx+0.32,y-0.32,y+0.32,PCB[1]+2.5,PCB[1]+8.5))
c3_hdr=trimesh.util.concatenate(hdr); c3_pins=trimesh.util.concatenate(pins)
parts.update({'c3_pcb':(c3_pcb,np.eye(4),'#20242b'),'c3_usb':(c3_usb,np.eye(4),'#b8bcc2'),'c3_chip':(c3_chip,np.eye(4),'#3a3f47'),
              'c3_hdr':(c3_hdr,np.eye(4),'#151515'),'c3_pins':(c3_pins,np.eye(4),'#d4af37')})
C3=['c3_pcb','c3_usb','c3_chip','c3_hdr','c3_pins']

# ---- viti ----
def screw_pan(L=6):   # testa bombata, asse z, punta verso -z, sotto testa a z=0
    h=trimesh.creation.cylinder(radius=2.75,height=2.0); h.apply_translation([0,0,1.0])
    s=trimesh.creation.cylinder(radius=1.5,height=L); s.apply_translation([0,0,-L/2])
    return trimesh.util.concatenate([h,s])
def screw_csk(L=8):  # svasata: testa a filo z=0, verso -z
    h=trimesh.creation.cone(radius=3.0,height=1.7); h.apply_transform(np.diag([1,1,-1,1.])); h.invert()
    cap=trimesh.creation.cylinder(radius=3.0,height=0.05); cap.apply_translation([0,0,0])
    s=trimesh.creation.cylinder(radius=1.5,height=L-1.7); s.apply_translation([0,0,-1.7-(L-1.7)/2])
    return trimesh.util.concatenate([h,cap,s])
# viti staffe nel frame del coperchio (testa sopra la piastra, z 15.8)
SCREWS_ST=[(x,y,15.8) for x,y in boss]
# viti coperchio: svasature in (+-77, 5.4 / 45.9) nel frame componente sc1 -> coperchio.stl
SCREWS_LID=[(x+SC1[0,3], y+cop.bounds[0,1], 0.0) for x in (-77,77) for y in (5.4,45.9)]
