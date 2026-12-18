import unreal as u,math,os
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
n='/Game/Characters/Mannequins/Anims/Unarmed/'
e=u.EditorAssetLibrary
idle=u.load_asset(n+'MM_Idle')
pose=u.AnimPoseExtensions
opt=u.AnimPoseEvaluationOptions()
# Sample the unarmed poses onto the upper body only. Lower-body deltas stay zero.
clips=[idle]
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
# Authored wrist coordinates relative to the resting character. Positive Y is forward.
# Each row specifies torso yaw and right/left wrist targets in centimetres.
motions=[
 [(-12,(-42,16,108),(29,24,115)),(-26,(-38,29,148),(26,36,104)),(-29,(-9,29,162),(12,42,115)),(-24,(-16,36,151),(15,41,123)),(-16,(-21,29,139),(19,46,131)),(14,(-12,76,145),(47,12,116)),(12,(-14,70,144),(48,14,114))],
 [(-10,(-52,3,116),(21,30,114)),(-31,(-64,-12,133),(13,47,147)),(-38,(-54,-18,164),(8,48,139)),(-35,(-45,-9,170),(8,45,144)),(-23,(-39,20,164),(17,45,137)),(14,(-15,74,140),(16,62,134)),(17,(-19,72,133),(20,59,126))],
 [(0,(-12,32,124),(11,36,127)),(0,(-6,39,154),(6,35,145)),(0,(-33,33,174),(33,33,174)),(0,(-60,24,163),(60,24,163)),(0,(-70,20,148),(70,20,148)),(0,(-73,22,117),(73,22,117)),(0,(-63,21,109),(63,21,109))],
 [(5,(-11,30,113),(12,34,114)),(0,(-15,42,123),(15,42,123)),(0,(-24,45,146),(24,45,146)),(0,(-28,40,161),(28,40,161)),(0,(-32,36,173),(32,36,173)),(0,(-38,27,184),(38,27,184)),(0,(-44,25,171),(44,25,171))],
 [(0,(-14,26,113),(14,24,134)),(-10,(7,35,130),(-6,27,147)),(-12,(9,33,139),(-9,29,155)),(-5,(-10,46,145),(11,45,154)),(2,(-22,55,151),(24,54,152)),(5,(-37,59,144),(37,58,145)),(3,(-42,48,137),(43,48,139))]]
times=[0,4,9,14,17,19,22,24,30]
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
def vec(v):return u.Vector(*v)
def dot(a,b):return a.x*b.x+a.y*b.y+a.z*b.z
def size(a):return math.sqrt(dot(a,a))
def unit(a):return a*(1/max(size(a),.000001))
def shortest(a,b):
    p,q=unit(a),unit(b)
    x=p.y*q.z-p.z*q.y
    y=p.z*q.x-p.x*q.z
    z=p.x*q.y-p.y*q.x
    w=1+dot(p,q)
    n=math.sqrt(x*x+y*y+z*z+w*w)
    return u.Quat(x/n,y/n,z/n,w/n) if n>.00001 else axis(180)
def world(name):return pose.get_bone_pose(rest,name,u.AnimPoseSpaces.WORLD)
def solve(yaw,right,left):
    # Rotate the torso, then solve the elbows analytically with a low, outward pole.
    swivel=axis(yaw,2)
    hip=world('pelvis').rotation
    center=world('spine_01').translation
    out={'spine_01':product(product(product(inv(hip),swivel),hip),track(rest,'spine_01').rotation)}
    neck=world('spine_05').rotation
    out['neck_01']=product(product(product(inv(neck),axis(-yaw*.72,2)),neck),track(rest,'neck_01').rotation)
    for side,target,sign in [('_r',right,-1),('_l',left,1)]:
        arm,fore,wrist=['%s%s'%(s,side) for s in ('upperarm','lowerarm','hand')]
        a,b,c=[world(s) for s in (arm,fore,wrist)]
        upper=b.translation-a.translation
        lower=c.translation-b.translation
        origin=center+turn(swivel,a.translation-center)
        direct=vec(target)-origin
        v=unit(direct)
        l1,l2=size(upper),size(lower)
        dist=min(l1+l2-.65,max(abs(l1-l2)+1,size(direct)))
        along=(dist*dist+l1*l1-l2*l2)/(2*dist)
        pole=vec((sign*.82,-.44,-1))
        elbow=v*along+unit(pole-v*dot(pole,v))*math.sqrt(max(0,l1*l1-along*along))
        qa=shortest(upper,elbow)
        qb=shortest(turn(qa,lower),v*dist-elbow)
        clav=product(swivel,world('clavicle'+side).rotation)
        out[arm]=product(inv(clav),product(qa,a.rotation))
        out[fore]=product(inv(product(qa,a.rotation)),product(qb,product(qa,b.rotation)))
    return out
for index,keys in enumerate(motions):
    path='/Game/SpellArt/A_Cast'+str(index)
    a=e.load_asset(path) if e.does_asset_exist(path) else e.duplicate_asset(n+'MM_Idle',path)
    poses=[{}]+[solve(*key) for key in keys]+[{}]
    c=a.controller
    c.open_bracket('Bake spell gesture',False)
    try:
        c.remove_all_bone_tracks(False)
        c.set_frame_rate(u.FrameRate(30,1),False)
        c.set_number_of_frames(u.FrameNumber(30),False)
        for b in bones:
            base=track(rest,b)
            rots=[p.get(b,base.rotation) for p in poses]
            r=[]
            for i in range(len(poses)-1):
                for f in range(times[i],times[i+1]):
                    t=(f-times[i])/(times[i+1]-times[i])
                    r.append(blend(rots[i],rots[i+1],t*t*(3-2*t)))
            r.append(rots[-1])
            c.add_bone_curve(b,False)
            assert c.set_bone_track_keys(b,[base.translation]*31,r,[base.scale3d]*31,False),b
    finally:
        c.close_bracket(False)
    a.set_editor_properties(dict(enable_root_motion=False,force_root_lock=True,ref_pose_seq=idle,
        ref_pose_type=u.AdditiveBasePoseType.ABPT_ANIM_FRAME,ref_frame_index=0,
        additive_anim_type=u.AdditiveAnimationType.AAT_LOCAL_SPACE_BASE))
    assert e.save_loaded_asset(a,False)
    u.log('Gesture baked '+path+' '+str(a.get_play_length()))
    audit=os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()),'../MagePoses.txt')
    with open(audit,'a' if index else 'w') as f:
        for i in (0,9,17,22,30):
            p=pose.get_anim_pose_at_time(a,i/30,opt)
            print(index,i,*[tuple(round(v) for v in pose.get_bone_pose(p,b,u.AnimPoseSpaces.WORLD).translation.to_tuple()) for b in ('hand_r','hand_l','foot_r')],file=f)
