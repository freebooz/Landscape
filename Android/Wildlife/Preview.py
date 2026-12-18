import bpy, numpy as np
from pathlib import Path
from mathutils import Vector
from math import radians, sin, cos
root=Path(__file__).resolve().parents[2]
out=root/'Saved'/'AndroidBuild'/'Wild'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=14
scene.cycles.use_denoising=True
scene.cycles.max_bounces=2
scene.render.resolution_x=2270
scene.render.resolution_y=1240
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
scene.world=bpy.data.worlds.new('Cool skylight')
scene.world.color=(.26,.34,.48)
tilt=radians(24)
rot=(radians(90)-tilt,0,0)
def xyz(x,y,z=0):
    return (x,(y-z*cos(tilt))/sin(tilt),z)
bpy.ops.object.camera_add(location=(0,-46*cos(tilt),46*sin(tilt)),rotation=rot)
cam=bpy.context.object
cam.data.type='ORTHO'
cam.data.ortho_scale=22.7
scene.camera=cam
def mat(name,rgba):
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    tree=m.node_tree
    bs=tree.nodes['Principled BSDF']
    bs.inputs['Roughness'].default_value=.86
    if rgba:
        bs.inputs['Base Color'].default_value=rgba
        bs.inputs['Specular IOR Level'].default_value=.08
    else:
        node=tree.nodes.new('ShaderNodeVertexColor')
        node.layer_name='Col'
        tree.links.new(node.outputs['Color'],bs.inputs['Base Color'])
    return m
def light(name,direction,power,color,deg):
    data=bpy.data.lights.new(name,'SUN')
    data.energy=power
    data.angle=radians(deg)
    data.color=color
    obj=bpy.data.objects.new(name,data)
    scene.collection.objects.link(obj)
    obj.rotation_euler=Vector(direction).to_track_quat('-Z','Y').to_euler()
light('Daybreak',(.51,.41,-.8),3.4,(1.,.87,.68),15)
light('Mist',(-.6,-.84,-.51),3.1,(.56,.89,1),18)
light('Fill',(-.8,.92,-.68),1.2,(.65,.84,1),35)
bpy.ops.mesh.primitive_plane_add(size=200)
bpy.context.object.data.materials.append(mat('Forest',(.021,.066,.065,1)))
coat=mat('Coats',None)
gold=mat('Gold',(.95,.63,.24,1))
white=mat('Ivory',(.91,.95,.91,1))
muted=mat('Sage',(.37,.69,.6,1))
font=bpy.data.fonts.load('C:/Windows/Fonts/msyh.ttc')
bold=bpy.data.fonts.load('C:/Windows/Fonts/msyhbd.ttc')
eng=bpy.data.fonts.load('C:/Windows/Fonts/arialbd.ttf')
def label(x,y,string,size,material,face,align='CENTER'):
    bpy.ops.object.text_add(location=xyz(x,y,3.55),rotation=rot)
    obj=bpy.context.object
    data=obj.data
    data.body=string
    data.font=face
    data.align_x=align
    data.align_y='CENTER'
    data.size=size
    data.materials.append(material)
    obj.visible_shadow=False
label(-10.42,5.27,'竹林晨径',.81,white,bold,'LEFT')
label(-6.9,5.24,'林间生灵',.55,gold,font,'LEFT')
label(10.42,5.25,'BAMBOO  VALLEY     /     WILDLIFE      01 — 10',.33,muted,eng,'RIGHT')
def rule(y):
    bpy.ops.mesh.primitive_plane_add(size=1,location=xyz(0,y,3.55),rotation=rot)
    obj=bpy.context.object
    obj.scale=(20.84,.012,1)
    obj.data.materials.append(muted)
    obj.visible_shadow=False
rule(4.64)
rule(-.49)
animals=[
('Wolf','灰狼',200,-37,1),('Fox','赤狐',340,-31,0),('Boar','野猪',300,-37,0),
('Bear','棕熊',500,-41,1),('Stag','雄鹿',400,-37,0),
('Bull','公牛',480,-41,1),('Frog','林蛙',200,-42,0),('Eagle','雄鹰',320,-57,1),
('Wasp','黄蜂',220,-15,0),('Butterfly','彩蝶',260,109,0)]
for k,(name,title,hp,angle,frame) in enumerate(animals):
    x=((k%5)-2)*4.24
    y=2.68-(k//5)*5.15
    f=np.load(out/(name+'.npz'))
    p=f['p'][frame].copy()
    tri=f['f']
    rgb=f['rgb']
    a=radians(angle)
    p[:,:2]=p[:,:2]@np.array([[cos(a),sin(a)],[-sin(a),cos(a)]])
    p[:,2]-=p[:,2].min()
    fly=k>=7
    v=p[:,1]*sin(tilt)+p[:,2]*cos(tilt)
    scale=min(3.54/np.ptp(p[:,0]),(2.56 if fly else 2.92)/np.ptp(v))
    p*=scale
    p[:,0]+=x-(p[:,0].min()+p[:,0].max())/2
    p[:,1]+=(y-(v.max()+v.min())/2*scale)/sin(tilt)
    if fly:
        p[:,2]+=.83
        p[:,1]-=.83*cos(tilt)/sin(tilt)
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(p.tolist(),[],tri.tolist())
    attr=mesh.color_attributes.new(name='Col',type='FLOAT_COLOR',domain='CORNER')
    attr.data.foreach_set('color',np.repeat(np.c_[rgb,np.ones(len(rgb))],3,axis=0).astype('f').ravel())
    mesh.materials.append(coat)
    obj=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    label(x,y-1.96,title,.41,white,bold)
    label(x,y-2.4,name.upper()+'    /    '+str(hp)+' HP',.247,gold,eng)
scene.render.filepath=str(root/'Dist'/'BambooValley-Wildlife-1.8.png')
bpy.ops.render.render(write_still=True)
