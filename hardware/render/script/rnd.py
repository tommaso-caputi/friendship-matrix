import pyvista as pv, numpy as np, trimesh
pv.OFF_SCREEN=True
def pvm(m, T=None):
    b=m.copy()
    if T is not None: b.apply_transform(T)
    f=np.c_[np.full(len(b.faces),3),b.faces].ravel()
    return pv.PolyData(np.asarray(b.vertices), f)
def plotter(size=(1600,1000)):
    p=pv.Plotter(off_screen=True, window_size=size, lighting='three lights')
    p.set_background('#f4f1ec', top='#ffffff'); p.enable_anti_aliasing('ssaa')
    return p
def add(p, mesh, color, **kw):
    kw.setdefault('smooth_shading',False); kw.setdefault('specular',0.25)
    return p.add_mesh(mesh, color=color, **kw)
