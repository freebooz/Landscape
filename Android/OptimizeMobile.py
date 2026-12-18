"""Run in the Android staging copy after PrepareMobile.py."""
import unreal as u
import json, os
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert levels.load_level('/Game/Maps/AlpineValley')
ed=u.get_editor_subsystem(u.EditorActorSubsystem)
sd=u.get_engine_subsystem(u.SubobjectDataSubsystem)
bp=u.SubobjectDataBlueprintFunctionLibrary
bamboo={'Emerald','Arch','Mist','Jade','Willow'}
def convert(a,src,m):
    # HISM performs cluster culling and selects mesh LODs per cluster.
    n=src.get_instance_count()
    xf=[src.get_instance_transform(i,True) for i in range(n)]
    owner=ed.spawn_actor_from_class(u.Actor,u.Vector(0,0,0))
    owner.set_actor_label('Mobile_'+m.get_name())
    root=sd.k2_gather_subobject_data_for_instance(owner)[0]
    h,reason=sd.add_new_subobject(u.AddNewSubobjectParams(parent_handle=root,new_class=u.HierarchicalInstancedStaticMeshComponent))
    dst=bp.get_object(bp.get_data(h))
    assert dst, str(reason)
    if owner.root_component:owner.root_component.set_mobility(u.ComponentMobility.STATIC)
    dst.set_mobility(u.ComponentMobility.STATIC)
    dst.set_static_mesh(m)
    dst.set_collision_profile_name(src.get_collision_profile_name())
    dst.set_collision_enabled(src.get_collision_enabled())
    for i,mat in enumerate(src.get_materials()):
        if mat:dst.set_material(i,mat)
    dst.add_instances(xf,False,True,False)
    assert dst.get_instance_count()==n
    for i in [0,n//2,n-1]:
        assert (dst.get_instance_transform(i,True).translation-xf[i].translation).length()<1
    src.modify()
    src.clear_instances()
    src.set_visibility(False)
    src.set_hidden_in_game(True)
    return dst
audit=[]
for a in list(ed.get_all_level_actors()):
    if isinstance(a,u.DirectionalLight) and a.root_component.intensity>0:
        c=a.root_component
        c.modify()
        c.set_editor_property('dynamic_shadow_cascades',1)
        c.set_editor_property('dynamic_shadow_distance_movable_light',2650.)
        c.set_editor_property('shadow_distance_fadeout_fraction',.5)
    for c in a.get_components_by_class(u.InstancedStaticMeshComponent):
        m=c.get_editor_property('static_mesh')
        if not m or c.get_instance_count()==0:continue
        name=m.get_name()
        if not isinstance(c,u.HierarchicalInstancedStaticMeshComponent):
            c=convert(a,c,m)
        c.modify()
        shadow=False
        if name in bamboo: dist,scale,lod,shadow=9500,.36,1,True
        elif name.startswith('SM_Canopy'):dist,scale,lod,shadow=15500,.46,1,True
        elif name.startswith('SM_Brush'):dist,scale,lod=3900,.5,1
        elif name.startswith('SM_Ridges'):dist,scale,lod,shadow=52000,.8,0,True
        elif name.startswith('SM_Shingle'):dist,scale,lod=3000,.75,0
        elif name in ('SM_Fallen','SM_Clover'):dist,scale,lod=1150,.48,1
        elif name in ('SM_Field','SM_Tuft'):dist,scale,lod=1750,.5,1
        else:dist,scale,lod=2300,.63,1
        c.set_cast_shadow(shadow)
        c.set_cull_distances(int(dist*.82),dist)
        c.set_lod_distance_scale(scale)
        if lod:
            c.set_editor_property('override_min_lod',True)
            c.set_editor_property('min_lod',lod)
        audit.append([name,c.get_instance_count(),dist,scale,lod,shadow])
assert sum(entry[1] for entry in audit if entry[0] in bamboo)==54148
assert levels.save_current_level()
with open(os.path.join(u.Paths.project_saved_dir(),'MobileGeometry.json'),'w') as f:json.dump(audit,f)
