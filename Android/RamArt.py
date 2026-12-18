import unreal as u
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
n='/Game/Characters/Mannequins/Anims/Unarmed/'
e=u.EditorAssetLibrary
idle=u.load_asset(n+'MM_Idle')
pose=u.AnimPoseExtensions
opt=u.AnimPoseEvaluationOptions()
# Sample the unarmed poses onto the upper body only. Lower-body deltas stay zero.
clips=[idle]+[u.load_asset(n+'Attack/MM_'+k) for k in ['Attack_01','ChargedAttack','Attack_02']]
def sample(i,t):
    return pose.get_anim_pose_at_time(clips[i],t,opt)
rest=sample(0,0)
bones=[str(b) for b in pose.get_bone_names(rest) if not str(b).startswith(('VB ','vb_'))]
def blend(a,b,t):
    p,q=[(k.x,k.y,k.z,k.w) for k in (a,b)]
    sign=-1 if sum(x*y for x,y in zip(p,q))<0 else 1
    d=[x*(1-t)+y*t*sign for x,y in zip(p,q)]
    mag=sum(x*x for x in d)**.5
    return u.Quat(*[x/mag for x in d])
def track(p,b):
    return pose.get_bone_pose(p,b,u.AnimPoseSpaces.LOCAL)
import math, os
# The capsule stays in place. Rotate the pelvis in component space while
# the arms brace and the legs lift, settle, and compress for recovery.
def product(q,r):
    a,b,c,d=q.x,q.y,q.z,q.w
    x,y,z,w=r.x,r.y,r.z,r.w
    return u.Quat(d*x+a*w+b*z-c*y,d*y+b*w+c*x-a*z,d*z+c*w+a*y-b*x,d*w-a*x-b*y-c*z)
def inv(q):
    return u.Quat(-q.x,-q.y,-q.z,q.w)
def turn(q,v):
    p=product(product(q,u.Quat(v.x,v.y,v.z,0)),inv(q))
    return u.Vector(p.x,p.y,p.z)
def axis(angle,i=0):
    a=math.radians(angle)*.5
    v=[0.,0.,0.,math.cos(a)]
    v[i]=math.sin(a)
    return u.Quat(*v)
def take(path,t):
    return pose.get_anim_pose_at_time(u.load_asset('/Game/Characters/Mannequins/Anims/'+path),t,opt)
brace=take('Death/MM_Death_Front_01',.142)
bend=take('Death/MM_Death_Front_01',.405)
# Frame, pitch, side tilt, displacement, pelvis height, source pose
keys=[(0,0,0,0,94,rest),(4,11,-5,-12,92,brace),(9,36,-7,-32,80,brace),
      (14,67,-8,-61,50,rest),(17,94,0,-76,22,rest),(21,88,4,-73,24,rest),
      (25,90,1,-70,19,rest),(32,89,2,-66,19,rest),(36,83,7,-63,23,brace),
      (41,63,14,-53,42,bend),(47,30,10,-29,68,bend),(52,7,4,-12,88,brace),
      (56,-2,0,-1,93,rest),(60,0,0,0,94,rest)]
ref=track(rest,'root').rotation
path='/Game/SpellArt/A_RamRecovery'
a=e.load_asset(path) if e.does_asset_exist(path) else e.duplicate_asset(n+'MM_Idle',path)
c=a.controller
c.open_bracket('Bake impact and recovery',False)
try:
    c.remove_all_bone_tracks(False)
    c.set_frame_rate(u.FrameRate(30,1),False)
    c.set_number_of_frames(u.FrameNumber(60),False)
    for bone in bones:
        base=track(rest,bone)
        rotations=[]
        offsets=[]
        for f,pitch,tilt,y,z,src in keys:
            q=track(src,bone).rotation
            pos=base.translation
            if bone=='pelvis':
                pos=turn(inv(ref),u.Vector(0,y,z))
                delta=product(axis(tilt,1),axis(pitch))
                q=product(product(product(inv(ref),delta),ref),base.rotation)
            elif bone=='root':
                q=base.rotation
            elif bone.startswith(('thigh','calf','foot')):
                q=blend(base.rotation,q,.46 if f>36 else .28)
                if bone in ('thigh_r','thigh_l'):
                    # Relax the idle stance asymmetry as the heels reach the ground.
                    hip=pose.get_bone_pose(rest,'pelvis',u.AnimPoseSpaces.WORLD).rotation
                    angle=(10 if bone=='thigh_r' else -5)*min(1,max(0,(f-4)/10),max(0,(44-f)/8))
                    q=product(product(product(inv(hip),axis(angle)),hip),q)
            rotations.append(q)
            offsets.append(pos)
        rots=[]
        trans=[]
        for i in range(len(keys)-1):
            start,end=keys[i][0],keys[i+1][0]
            for frame in range(start,end):
                t=(frame-start)/(end-start)
                t=t*t*(3-2*t)
                rots.append(blend(rotations[i],rotations[i+1],t))
                trans.append(offsets[i]*(1-t)+offsets[i+1]*t)
        c.add_bone_curve(bone,False)
        assert c.set_bone_track_keys(bone,trans+[offsets[-1]],rots+[rotations[-1]],[base.scale3d]*61,False)
finally:
    c.close_bracket(False)
a.set_editor_properties(dict(enable_root_motion=False,force_root_lock=True))
assert e.save_loaded_asset(a,False)
root=os.path.dirname(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()).rstrip('/\\')))
with open(os.path.join(root,'recovery.txt'),'w') as log:
    for f in range(0,61,3):
        p=pose.get_anim_pose_at_time(a,f/30,opt)
        print(f,*[tuple(round(v) for v in pose.get_bone_pose(p,b,u.AnimPoseSpaces.WORLD).translation.to_tuple()) for b in ('head','pelvis','foot_r','foot_l','hand_r')],file=log)
for name in ['Cue%d.wav'%k for k in range(11,15)]+['Spell2.png','Bag11.png']:
    task=u.AssetImportTask()
    for key,val in dict(automated=True,save=True,filename=os.path.join(root,'Icons',name),destination_path='/Game/SpellArt',replace_existing=True).items():
        task.set_editor_property(key,val)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    obj=u.load_asset('/Game/SpellArt/'+name.split('.')[0])
    assert obj
    if name.endswith('.png'):
        obj.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
        obj.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
        assert e.save_loaded_asset(obj,False)
