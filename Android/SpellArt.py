import unreal as u,os
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
tools=u.AssetToolsHelpers.get_asset_tools()
d='/Game/SpellArt'
root=os.path.dirname(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()).rstrip('/\\')))
for i in range(5):
    task=u.AssetImportTask()
    for key,val in dict(automated=True,save=True,filename=os.path.join(root,'Icons','Spell%d.png'%i),destination_path=d,replace_existing=True).items():
        task.set_editor_property(key,val)
    tools.import_asset_tasks([task])
    t=u.load_asset(d+'/Spell%d'%i)
    assert t
    t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
    t.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
    u.EditorAssetLibrary.save_loaded_asset(t)
me=u.MaterialEditingLibrary
def make(name,shader,add=True):
    m=u.load_asset(d+'/'+name) if u.EditorAssetLibrary.does_asset_exist(d+'/'+name) else tools.create_asset(name,d,u.Material,u.MaterialFactoryNew())
    me.delete_all_material_expressions(m)
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE if add else u.BlendMode.BLEND_OPAQUE)
    m.set_editor_property('two_sided',True)
    ex=me.create_material_expression(m,u.MaterialExpressionCustom,-300,0)
    params=[]
    for i,(key,cls) in enumerate([('TexCoord',u.MaterialExpressionTextureCoordinate),('Clock',u.MaterialExpressionTime),('Edge',u.MaterialExpressionFresnel),('Tint',u.MaterialExpressionVectorParameter)]):
        obj=me.create_material_expression(m,cls,-750,i*190)
        if key=='Tint':
            obj.set_editor_property('parameter_name','Tint')
            obj.set_editor_property('default_value',u.LinearColor(1,1,1,1))
        inp=u.CustomInput()
        inp.set_editor_property('input_name',key)
        params.append((obj,key,inp))
    ex.set_editor_property('inputs',[p[2] for p in params])
    ex.set_editor_property('code',shader)
    ex.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
    for obj,key,_ in params:assert me.connect_material_expressions(obj,'',ex,key)
    assert me.connect_material_property(ex,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    # Shaders are compiled by the Android cooker.
    assert u.EditorAssetLibrary.save_loaded_asset(m)
make('M_Rune','''
float2 p=TexCoord*2-1;float r=length(p),a=atan2(p.y,p.x+0.00001)+Clock*0.9;
float w=abs(cos(a*6)), h=abs(sin(3*a));
float ring=saturate(1-abs(r-.88)*110)+saturate(1-abs(r-.71)*130)*.65;
float petal=saturate(1-abs(r-(.52+.18*cos(a*6)))*80);
float mark=step(.74,r)*step(r,.85)*pow(w,28)*2;
float halo=exp2(-32*abs(r-.8));
return Tint.rgb*(ring+mark+petal+halo*.7+.18*saturate(1-r)) * (1+.18*sin(Clock*6));
''')
make('M_Aegis','''
float2 p=TexCoord*float2(18,9)*float2(1,1.732);
float2 cell=float2(1,1.732);
float2 a=frac(p/cell)-.5,b=frac(p/cell+.5)-.5;
a*=cell;b*=cell;float2 q=abs(dot(a,a)<dot(b,b)?a:b);
float rimLine=smoothstep(.463,.5,max(q.x,dot(q,float2(.5,.866))));
float wave=pow(saturate(cos(Clock*3+TexCoord.y*10)),10);
return Tint.rgb*(.023+Edge*1.6+rimLine*(.10+.55*wave)+wave*.09);
''')
make('M_Bloom','''
float2 p=TexCoord*float2(16,3);p.y+=Clock*1.6;
float hash=frac(sin(dot(floor(p),float2(41.7,11.3)))*173.0);
float2 q=abs(frac(p)-.5);float glint=saturate(1-min(max(q.x*22,q.y*4),max(q.y*22,q.x*4)));
float band=abs(frac(TexCoord.y*2+Clock*.8+TexCoord.x*2)-.5);
return Tint.rgb*(glint*step(.38,hash)*3+exp2(-band*70)*.55+.035)*saturate(sin(TexCoord.y*3.1415926)*2);
''')
make('M_Flare','return Tint.rgb*(1.0+Edge*1.2);')
make('M_Beast','return Tint.rgb*(.38+.45*(1-TexCoord.y)+Edge*.9);',False)
