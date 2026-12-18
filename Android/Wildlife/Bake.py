import bpy,numpy as np
from pathlib import Path
from mathutils import Vector
src=Path(__file__).resolve().parent/'Source'
out=src.parents[2]/'Saved'/'AndroidBuild'/'Wild'
out.mkdir(parents=True,exist_ok=True)
def load(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str((src/(name+'.glb')).resolve()))
    sc=bpy.context.scene
    rig=next((o for o in sc.objects if o.type=='ARMATURE'),None)
    meshes=[o for o in sc.objects if o.type=='MESH' and o.name!='Icosphere']
    return sc,rig,meshes
def evaluate(meshes,material=False):
    dg=bpy.context.evaluated_depsgraph_get()
    verts=[];faces=[];colors=[];idx=0
    for o in meshes:
        ev=o.evaluated_get(dg)
        mesh=ev.data
        coords=np.empty(len(mesh.vertices)*3,dtype=np.float32)
        mesh.vertices.foreach_get('co',coords)
        world=np.array(ev.matrix_world)
        verts.append(coords.reshape(-1,3)@world[:3,:3].T+world[:3,3])
        if material:
            mesh.calc_loop_triangles()
            tris=mesh.loop_triangles
            faces.append(np.array([tri.vertices[:] for tri in tris])+idx)
            matids=np.array([tri.material_index for tri in tris])
            image=None
            palette=[]
            for m in mesh.materials:
                if m.node_tree:
                    for node in m.node_tree.nodes:
                        if node.type=='TEX_IMAGE' and node.image and node.image.colorspace_settings.name=='sRGB':
                            image=node.image
                color=next((tuple(n.inputs['Base Color'].default_value[:3]) for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED'),tuple(m.diffuse_color[:3])) if m.node_tree else tuple(m.diffuse_color[:3])
                palette.append(color)
            if image:
                w,h=image.size
                buf=np.empty(w*h*4,np.float32);image.pixels.foreach_get(buf)
                uv=np.array([a.uv[:] for a in mesh.uv_layers.active.data])
                loops=np.array([tri.loops[:] for tri in tris])
                pts=uv[loops].mean(1)
                col=buf.reshape(h,w,4)[np.clip((pts[:,1]*h).astype(int),0,h-1),np.clip((pts[:,0]*w).astype(int),0,w-1),:3]
            else:col=np.array(palette)[matids]
            colors.append(col)
        idx+=len(mesh.vertices)
    return (np.vstack(verts),np.vstack(faces),np.vstack(colors)) if material else np.vstack(verts)

# Dimensions in centimetres, relative to a 1.8 m character.
sizes=dict(Wolf=245,Bull=286,Fox=195,Frog=145,Stag=254,Bear=292,
           Boar=207,Butterfly=158,Eagle=235,Wasp=132)
def orient(name,p):
    x,y,z=p.T
    if name=='Wasp': return p
    if name=='Butterfly': return np.stack((-.57*y+.82164*z,x,.82164*y+.57*z),axis=1)
    return np.stack((-y,x,z),axis=1)

def animate(name,base,clip,t):
    # Secondary animation for the four animals that ship without a rig.
    x,y,z=base.T
    a=2*np.pi*t
    strike=np.sin(np.pi*t)**4 if clip==2 else 0.
    if name in ('Butterfly','Eagle'):
        eagle=name=='Eagle'
        side=np.sign(y)
        span=np.maximum(0,abs(y)-(14 if eagle else 6))
        wing=np.clip(span/24,0,1)
        theta=np.radians((-30+28*np.sin(a) if eagle else 9+39*np.sin(a))-20*strike)*wing
        rel=z+(27 if eagle else 0)
        u=span*np.cos(theta)-rel*np.sin(theta)
        v=span*np.sin(theta)+rel*np.cos(theta)
        return np.stack((x+strike*24,y+side*(u-span),z+v-rel+3*np.sin(a-.65)-strike*25),axis=1)
    size=sizes[name]
    h=z/np.max(z)
    legs=np.clip(1-h/.51,0,1)**1.35
    front=np.clip(x/size*5-.54,0,1)
    breathe=np.sin(a)*.014*size
    if clip in (1,3):
        run=clip==3
        phase=a+np.pi*(x>0)+(0.85 if run else np.pi)*(y>0)
        sweep=np.sin(phase)*size*(.15 if run else .093)
        lift=np.maximum(np.cos(phase),0)*size*(.071 if run else .045)
        bob=(1-np.cos(a if run else 2*a))*(3.6 if run else 1.5)
        return np.stack((x+sweep*legs,y,z+lift*legs+bob*(1-legs)-front*(7 if run else 0)),axis=1)
    return np.stack((x+h*strike*size*.075,y*(1+.015*np.sin(a)*h),z+h*breathe-strike*front*size*.095),axis=1)

def sample(name):
    sc,rig,ms=load(name)
    if not rig and name!='Bear':
        for obj in ms:
            dec=obj.modifiers.new('Mobile','DECIMATE')
            dec.ratio=.21 if name=='Eagle' else .27
            dec.use_collapse_triangulate=True
    if rig:
        data=rig.animation_data
        data.use_nla=False
        actions={a.name.split('|')[-1]:a for a in bpy.data.actions}
        clips={'Wasp':['Wasp_Flying','Wasp_Flying','Wasp_Attack','Wasp_Flying'],
               'Frog':['Frog_Idle','Frog_Jump','Frog_Attack','Frog_Jump']}.get(name,
               ['Idle','Walk','Attack_Headbutt' if name in ('Bull','Stag') else 'Attack','Gallop'])
        def pose(clip,t):
            action=actions[clips[clip]]
            if data.action!=action:
                data.action=action
                data.action_slot=action.slots[0]
            first,last=action.frame_range
            f=first+(last-first)*t
            sc.frame_set(int(f),subframe=f%1)
        pose(0,0.)
    verts,faces,col=evaluate(ms,True)
    p=orient(name,verts)
    pivot=(p.max(0)+p.min(0))/2
    if name not in ('Butterfly','Eagle','Wasp'): pivot[2]=p[:,2].min()
    scale=sizes[name]/np.ptp(p,axis=0).max()
    base=(p-pivot)*scale
    frames=[]
    for clip in range(4):
        for t in np.linspace(0,1,32):
            if rig:
                pose(clip,t)
                sample=(orient(name,evaluate(ms))-pivot)*scale
            else:
                sample=animate(name,base,clip,t)
            frames.append(sample)
    # Keep markings legible in shaded bamboo groves.
    if name in ('Bear','Eagle'): col=col**.83
    if name=='Boar': col=col**1.1*[.85,.68,.55]
    if name=='Bull': col=col**.72
    frames=np.asarray(frames,dtype='f')
    if name not in ('Butterfly','Wasp','Eagle'):
        frames[:,:,2]-=np.minimum(frames[:,:,2].min(1),0)[:,None]
    return frames,faces,col.clip(0,1)

def save(name,frames,tri,col):
    # One column per unique animated vertex. Each strip stores four 32-frame clips.
    assert np.isfinite(frames).all() and np.isfinite(col).all()
    _,indices,inv=np.unique(np.round(frames[::8].transpose(1,0,2).reshape(len(frames[0]),-1),3),axis=0,return_index=True,return_inverse=True)
    inv=inv.reshape(-1)
    n=len(indices)
    w=min(1024,1<<(n-1).bit_length())
    h=128*(1<<((n-1)//w).bit_length())
    assert h<=1024,(name,n)
    atlas=np.zeros((h,w,4),np.float32)
    atlas[...,3]=1.
    ids=np.arange(n)
    for k in range(128):
        atlas[(ids//w)*128+k,ids%w,:3]=(frames[k,indices]-frames[0,indices])*[1,-1,1]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    im=bpy.data.images.new('Motion',width=w,height=h,alpha=True,float_buffer=True)
    im.colorspace_settings.name='Non-Color'
    im.pixels.foreach_set(atlas[::-1].copy().ravel())
    im.filepath_raw=str(out/('T_'+name+'.exr'))
    im.file_format='OPEN_EXR'
    im.save()
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata((frames[0]/100).tolist(),[],tri.tolist())
    uv=mesh.uv_layers.new(name='MotionUV')
    lookup=inv[tri.ravel()]
    uv.data.foreach_set('uv',np.stack(((lookup%w+.5)/w,1-((lookup//w)*128+.5)/h),axis=1).astype('f').ravel())
    attr=mesh.color_attributes.new(name='Col',type='FLOAT_COLOR',domain='CORNER')
    attr.data.foreach_set('color',np.repeat(np.c_[col,np.ones(len(col))],3,axis=0).astype('f').ravel())
    mesh.color_attributes.active_color=attr
    mesh.update()
    obj=bpy.data.objects.new('SM_'+name,mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active=obj
    obj.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(out/('SM_'+name+'.fbx')),use_selection=True,object_types={'MESH'},
        add_leaf_bones=False,bake_anim=False,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,colors_type='SRGB',mesh_smooth_type='FACE')
    print('WILDLIFE',name,len(tri),n,w,h,'idle',np.round(np.ptp(frames[0],axis=0)), 'limits',frames.min((0,1)).round(),frames.max((0,1)).round(),flush=True)
    np.savetxt(out/(name+'.csv'),np.c_[frames[0,indices]*[1,-1,1],ids],delimiter=',')
    np.savez(out/(name+'.npz'),p=frames[[0,42,76,110]]/100,f=tri,rgb=col)
for name in sizes:
    save(name,*sample(name))
