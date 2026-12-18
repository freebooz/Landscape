import unreal as u, os
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
tools=u.AssetToolsHelpers.get_asset_tools()
d='/Game/SpellArt'
e=u.EditorAssetLibrary
folder=os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(folder,'SpellArt.py'),encoding='utf-8-sig') as src:
    code=src.read()
    exec(code[code.index('me=u.MaterialEditingLibrary'):code.index("make('M_Rune'")])
path=d+'/MPC_IceNova'
mpc=e.load_asset(path) if e.does_asset_exist(path) else tools.create_asset('MPC_IceNova',d,u.MaterialParameterCollection,u.MaterialParameterCollectionFactoryNew())
if not mpc.get_editor_property('vector_parameters'):
    v=u.CollectionVectorParameter()
    v.set_editor_property('parameter_name','SnowField')
    v.set_editor_property('default_value',u.LinearColor(0,0,0,0))
    mpc.set_editor_property('vector_parameters',[v])
    assert e.save_loaded_asset(mpc,False)
m=u.load_asset('/Game/Materials/M_Alpine')
m.modify()
node=next(c for c in u.ObjectIterator(u.MaterialExpressionCustom) if c.get_outer()==m and c.get_name().endswith('_0'))
inputs=list(node.get_editor_property('inputs'))
if not any(str(i.get_editor_property('input_name'))=='SnowZone' for i in inputs):
    param=me.create_material_expression(m,u.MaterialExpressionCollectionParameter,-1175,-820)
    param.set_editor_property('collection',mpc)
    param.set_editor_property('parameter_name','SnowField')
    p=u.CustomInput()
    p.set_editor_property('input_name','SnowZone')
    node.set_editor_property('inputs',inputs+[p])
    assert me.connect_material_expressions(param,'',node,'SnowZone')
base=node.get_editor_property('code').split('return mixed*')[0].split('// snow field')[0]
assert 'float3 mixed' in base
node.set_editor_property('code',base+'''// snow field
if(SnowZone.z>.001){
 float2 rel=(P.xy-SnowZone.xy)*.00071428571;
 float r2=dot(rel,rel);
 if(r2<1.14){
  float dust=saturate(road.r*.6+turf.g*.6+.3*bed.g);
  float r=sqrt(r2)+.1*(dust-.35)+.014*sin(u.x*3+u.y*5)+.027*cos(u.x*2.3-u.y);
  float growth=saturate(SnowZone.z*1.13);
  float snow=(1-smoothstep(.78*growth,1.01*growth+.002,r))*saturate(SnowZone.z*2.4)*smoothstep(.45,.84,N.z);
  float glitter=pow(saturate(road.r*1.7),9);
  float3 frost=lerp(float3(.54,.79,.93),float3(1,1,1),saturate(.88*dust+glitter));
  mixed=lerp(mixed,frost*(.84+.22*dust),snow*.94);
 }
}
return mixed*lerp(float3(.98,.95,.91),float3(.29,.37,.48),shade*.94);''')
assert e.save_loaded_asset(m,False)
make('M_ColdMist','''
float2 p=TexCoord;
float2 q=2*p-1;
float2 flow=float2(p.y*6-Clock*.48,p.x*2.43+Clock*.19);
float curl=sin(flow.x*2+sin(flow.y*4+Clock*.75))+cos(flow.y*5+sin(flow.x*1.6));
float n=sin(flow.x*3.8+curl)*.18+cos(flow.y*7+curl)*.13;
float haze=saturate(.58+n+.118*curl);
float border=saturate(1-q.x*q.x-q.y*q.y);
float glint=pow(saturate(cos(flow.x*10+flow.y*8)*sin(flow.y*22+flow.x*3)),24);
return Tint.rgb*border*border*(.45*haze+.53*glint);
''')
make('M_Corona','''
float2 p=TexCoord*2-1;
float r=length(p),a=atan2(p.y,p.x+.00001);
float ring=exp2(-126*abs(r-.72-.023*sin(9*a+Clock*5)));
float filigree=exp2(-88*abs(r-.55-.096*sin(a*6-Clock*4)));
float diamond=pow(saturate(cos(a*8+Clock*3)),18);
float flare=pow(saturate(1-abs(p.x*p.y)*55),5)*pow(saturate(1-r),2);
float spark=pow(saturate(sin(a*21+Clock*3)*cos(r*25-Clock*7)),9);
return Tint.rgb*(ring*.52+filigree*.69+diamond*exp2(-16*abs(r-.71))+flare*1.23+spark*.6)*saturate((1-r)*5);
''')
make('M_Aegis','''
float2 p=TexCoord*float2(18,9)*float2(1,1.732);
float2 cell=float2(1,1.732);
float2 a=(frac(p/cell)-.5)*cell,b=(frac(p/cell+.5)-.5)*cell;
float2 q=abs(dot(a,a)<dot(b,b)?a:b);
float edge=smoothstep(.464,.5,max(q.x,dot(q,float2(.5,.866))));
float wave=pow(saturate(cos(Clock*3+TexCoord.y*10)),10);
float echo=exp2(-107*abs(frac(TexCoord.y*2.0-Clock*.45)-.5));
return Tint.rgb*(.012+Edge*1.22+edge*(.094+.49*wave)+wave*.067+.08*echo);
''')
root=os.path.dirname(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()).rstrip('/\\')))
for i in (0,1,2,3,4,5,6,7,9,15,16):
    task=u.AssetImportTask()
    for key,val in dict(automated=True,save=True,filename=os.path.join(root,'Icons','Cue%d.wav'%i),destination_path=d,replace_existing=True).items():
        task.set_editor_property(key,val)
    tools.import_asset_tasks([task])
    assert u.load_asset(d+'/Cue%d'%i)
