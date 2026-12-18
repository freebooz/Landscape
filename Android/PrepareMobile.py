"""Prepare only the staged copy, never the desktop map."""
import unreal as u

assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
assert levels.load_level('/Game/Maps/AlpineValley')
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
def actors(cls):
    return u.GameplayStatics.get_all_actors_of_class(world,cls)
def set_props(obj, **props):
    obj.modify()
    for name,value in props.items():
        obj.set_editor_property(name,value)
def asset(name):
    a = u.load_asset(name)
    assert a, name
    return a

sky = actors(u.SkyLight)[0].root_component
set_props(sky,real_time_capture=False,source_type=u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP,
          cubemap=asset('/Engine/MapTemplates/Sky/DaylightAmbientCubemap'),
          lower_hemisphere_color=u.LinearColor(.13,.15,.17,1),intensity=1.15)
sun = next(x.root_component for x in actors(u.DirectionalLight) if x.root_component.intensity>0)
set_props(sun,intensity=3.6,cascade_distribution_exponent=2.0,cascade_transition_fraction=.25,
          dynamic_shadow_cascades=2,shadow_distance_fadeout_fraction=.45)
sub = u.get_editor_subsystem(u.EditorActorSubsystem)
dome = next((a for a in actors(u.StaticMeshActor) if a.get_actor_label()=='Mobile Sky'),None)
if not dome:
    dome = sub.spawn_actor_from_class(u.StaticMeshActor,u.Vector(0,0,0))
    dome.set_actor_label('Mobile Sky')
mesh = dome.static_mesh_component
mesh.set_static_mesh(asset('/Engine/EngineSky/SM_SkySphere'))
mesh.set_material(0,asset('/Engine/EngineSky/SkyAtmosphere/SkyAtmosphere_MaterialSkyDome'))
mesh.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
mesh.set_cast_shadow(False)
scale = 550000.0 / mesh.static_mesh.get_bounds().sphere_radius
dome.set_actor_scale3d(u.Vector(scale,scale,scale))
assert levels.save_current_level()
u.log('Mobile lighting prepared')
