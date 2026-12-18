"""Build the ten mobile animal meshes, motion textures and lit materials in the staging project."""
import unreal as u
from pathlib import Path
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.EditorAssetLibrary
me=u.MaterialEditingLibrary
d='/Game/Wildlife'
folder=Path(__file__).resolve().parents[2]/'Saved'/'AndroidBuild'/'Wild'
u.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')

def props(obj,**settings):
    for key,value in settings.items():
        obj.set_editor_property(key,value)
    return obj

def ingest(file):
    task=props(u.AssetImportTask(),automated=True,save=True,filename=str(file),destination_path=d,replace_existing=True,replace_existing_settings=True)
    if file.suffix=='.fbx':
        opts=props(u.FbxImportUI(),automated_import_should_detect_type=False,import_mesh=True,import_as_skeletal=False,
            mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH,import_materials=False,import_textures=False,import_animations=False)
        props(opts.get_editor_property('static_mesh_import_data'),auto_generate_collision=False,generate_lightmap_u_vs=False,
              vertex_color_import_option=u.VertexColorImportOption.REPLACE,combine_meshes=True,convert_scene=True,force_front_x_axis=False)
        props(task,options=opts,factory=u.FbxFactory())
    tools.import_asset_tasks([task])
    assert task.get_editor_property('imported_object_paths'),str(file)
    asset=u.load_asset(d+'/'+file.stem)
    assert asset,file
    return asset

def material(name,tex):
    mat='M_'+name
    m=lib.load_asset(d+'/'+mat) if lib.does_asset_exist(d+'/'+mat) else tools.create_asset(mat,d,u.Material,u.MaterialFactoryNew())
    m.modify()
    me.delete_all_material_expressions(m)
    def node(typ,x,y,**settings):
        return props(me.create_material_expression(m,typ,x,y),**settings)
    # UE packs vertex colors back to sRGB bytes in a static mesh. Recover the
    # original pigment and use a broad warm key to separate facets in deep shade.
    color=node(u.MaterialExpressionVertexColor,-1280,-270)
    pigment=node(u.MaterialExpressionMultiply,-960,-270)
    for pin in ('A','B'):
        assert me.connect_material_expressions(color,'',pigment,pin)
    assert me.connect_material_property(pigment,'',u.MaterialProperty.MP_BASE_COLOR)
    rough=node(u.MaterialExpressionConstant,-240,-150,r=.84)
    assert me.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    normal=node(u.MaterialExpressionPixelNormalWS,-940,-20)
    view=node(u.MaterialExpressionCameraVectorWS,-940,170)
    flash=node(u.MaterialExpressionScalarParameter,-940,310,parameter_name='Hit',default_value=0.)
    fill=node(u.MaterialExpressionCustom,-470,180,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    pins={'Pigment':pigment,'SurfaceDir':normal,'ToEye':view,'HitLight':flash}
    props(fill,inputs=[props(u.CustomInput(),input_name=n) for n in pins],code="""
float key = saturate(.47+.68*dot(SurfaceDir, float3(-.48,-.64,.60)));
float upLight = saturate(.47+.53*SurfaceDir.z);
float edge = 1-saturate(dot(SurfaceDir,ToEye));
float3 warm = float3(.34,.20,.105) + key*key*float3(1.12,.78,.43);
float3 rim = edge*edge*edge * upLight * float3(.115,.108,.079);
return Pigment * warm + rim + HitLight;
""")
    for key,src in pins.items():
        assert me.connect_material_expressions(src,'',fill,key)
    assert me.connect_material_property(fill,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    motion=node(u.MaterialExpressionTextureObject,-1080,360,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    coord=node(u.MaterialExpressionTextureCoordinate,-1080,670)
    frame=node(u.MaterialExpressionScalarParameter,-1080,870,parameter_name='Frame',default_value=0.)
    previous=node(u.MaterialExpressionScalarParameter,-1080,1070,parameter_name='Previous',default_value=0.)
    blend=node(u.MaterialExpressionScalarParameter,-1080,1270,parameter_name='Blend',default_value=1.)
    offset=node(u.MaterialExpressionCustom,-680,500,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs=[]
    for key in ('Motion','TexCoord','AnimFrame','LastFrame','BlendWeight'):
        inputs.append(props(u.CustomInput(),input_name=key))
    props(offset,inputs=inputs,code='''
float2 dy=float2(0,1.0/%d.0);
float3 current=Texture2DSampleLevel(Motion,MotionSampler,TexCoord+dy*AnimFrame,0).xyz;
if(BlendWeight>=1.0) return current;
float3 last=Texture2DSampleLevel(Motion,MotionSampler,TexCoord+dy*LastFrame,0).xyz;
return lerp(last,current,BlendWeight);
'''%tex.blueprint_get_size_y())
    for param,obj in zip(inputs,[motion,coord,frame,previous,blend]):
        assert me.connect_material_expressions(obj,'',offset,str(param.get_editor_property('input_name')))
    world=node(u.MaterialExpressionTransform,-350,500,transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,transform_type=u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    assert me.connect_material_expressions(offset,'',world,'')
    assert me.connect_material_property(world,'',u.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    assert lib.save_loaded_asset(m,False)
    return m

for name in ('Wolf','Bear','Boar','Fox','Stag','Bull','Frog','Eagle','Wasp','Butterfly'):
    sm=ingest(folder/('SM_'+name+'.fbx'))
    t=ingest(folder/('T_'+name+'.exr'))
    props(t,compression_settings=u.TextureCompressionSettings.TC_HDR,srgb=False,
          mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,filter=u.TextureFilter.TF_BILINEAR,never_stream=True)
    assert t.blueprint_get_size_x()==1024
    assert lib.save_loaded_asset(t,False)
    m=material(name,t)
    sm.set_material(0,m)
    props(sm,positive_bounds_extension=u.Vector(55,28,65),negative_bounds_extension=u.Vector(90,28,65))
    assert lib.save_loaded_asset(sm,False)
    assert sm.get_num_sections(0)==1
    u.log('WILDLIFE %s %s %s %s'%(name,sm.get_bounds().box_extent,sm.get_num_sections(0),t.blueprint_get_size_y()))
