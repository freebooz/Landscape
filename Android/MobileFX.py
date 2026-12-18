import unreal as u,os
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
tools=u.AssetToolsHelpers.get_asset_tools()
d='/Game/SpellArt'
root=os.path.dirname(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()).rstrip('/\\')))
for n in ['Cue%d.wav'%i for i in range(11)]+['Canopy.png']:
 task=u.AssetImportTask()
 for k,v in dict(automated=True,save=True,filename=os.path.join(root,'Icons',n),destination_path=d,replace_existing=True).items():task.set_editor_property(k,v)
 tools.import_asset_tasks([task])
 obj=u.load_asset(d+'/'+n.split('.')[0])
 assert obj,n
obj.set_editor_property('srgb',False)
u.EditorAssetLibrary.save_loaded_asset(obj)
m=u.load_asset('/Game/Materials/M_Alpine')
m.modify()
for c in u.ObjectIterator(u.MaterialExpressionTextureObject):
 if c.get_outer()==m and c.get_editor_property('texture').get_name() in ('T_ClayFissures','Canopy'):
  c.modify()
  c.set_editor_property('texture',obj)
  c.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
nodes={int(c.get_name().split('_')[-1]):c for c in u.ObjectIterator(u.MaterialExpressionCustom) if c.get_outer()==m}
def setcode(i,s):
 nodes[i].modify()
 nodes[i].set_editor_property('code',s)
setcode(6,'''float2 p=TrackUV.xy/.45;
float2 uv=float2(dot(p,float2(.81,.59)),dot(p,float2(-.59,.81)));
float mask=Texture2DSample(Fracture,FractureSampler,uv*float2(.045,.069)).r;
float shade=Texture2DSample(Fracture,FractureSampler,p*.083).r;
return float4(0,0,0,saturate(mask*1.25+shade*.76));''')
setcode(0,'''float3 w=P*.01;
float2 u=w.xy;float x=u.x;
float2 tc=TrackUV.xy*(.17857/.45);
float3 road=Texture2DSample(Earth,EarthSampler,tc).rgb*float3(1.05,.73,.445);
float3 turf=Texture2DSample(Sod,SodSampler,u*.32).rgb*float3(.21,.83,.21);
float3 bed=Texture2DSample(LeafMap,LeafMapSampler,u/6.).rgb;
float cover=Texture2DSample(CanopyMap,CanopyMapSampler,u/2048.+.5).r;
float d=1-TrackUV.w;
float grass=smoothstep(.18,1,d+.63*(turf.g-.14));
float3 clay=lerp(road,Texture2DSample(Loam,LoamSampler,u*.84).rgb*float3(1.62,.96,.36),saturate(Wet*1.32));
float3 ground=lerp(turf,bed,smoothstep(.14,.64,cover));
ground=lerp(ground,float3(.24,.26,.26),smoothstep(.26,.58,1-N.z));
float3 mixed=lerp(clay,ground,grass);
float shade=Faults.w;
return mixed*lerp(float3(.98,.95,.91),float3(.29,.37,.48),shade*.94);''')
setcode(2,'return .85-.43*saturate(Wet);')
setcode(4,'''float2 a=Texture2DSample(Relief,ReliefSampler,TrackUV.xy*(.17857/.45)).rg*2-1;
a*=.27*TrackUV.w*(1-.67*Wet);return float3(a,sqrt(saturate(1-dot(a,a))));''')
setcode(3,'''float2 p=P.xy*.01;float x=p.x;
float d=abs(p.y-115*sin(.005*x)-55*cos(.009*x))*rsqrt(1+pow(abs(.575*cos(.005*x)-.495*sin(.009*x)),2));
float by=p.y+21;
float bd=length(float2((x+560-.64*by-9*sin(.034*by))*.8,max(0,max(p.y-64,-.72*by-.69*(x+560)))));
float edge=min(d,bd*1.16)+.38*sin(x*1.2+p.y*.65)+.25*cos(p.y*2.3);
return float4(p*.45,0,1-smoothstep(1.72,5.6,edge));''')
assert u.EditorAssetLibrary.save_loaded_asset(m)
