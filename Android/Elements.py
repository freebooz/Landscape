import unreal as u,os
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
folder=os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(folder,'LootArt.py'),encoding='utf-8-sig') as src:exec(src.read())
with open(os.path.join(folder,'SpellArt.py'),encoding='utf-8-sig') as src:
    code=src.read()
    exec(code[code.index('me=u.MaterialEditingLibrary'):code.index("make('M_Rune'")])
make('M_Burning_Embers','''
float2 uv=TexCoord;
float h=uv.x;
float v=uv.y*2-1;
float swing=sin(9*h-Clock*8+sin(v*4+Clock))*h*.19+sin(17*h-Clock*12)*h*.084;
float f=abs(v+swing)+.62*h+.14*sin(v*8+h*4-Clock*9)+.075*sin(v*13+h*10-Clock*16);
float fade=smoothstep(0,.16,h)*(1-smoothstep(.65,1,h));
float shell=(1-smoothstep(.4,.7,f))*fade;
float core=(1-smoothstep(.2,.48,f))*fade;
float ember=smoothstep(.976,.999,sin(v*38+h*3)*cos(h*23-Clock*18))*fade;
return Tint.rgb*(float3(1.25,.125,.009)*shell+float3(1.,.74,.12)*core+float3(1.8,.55,.08)*ember);
''')
make('M_Frost_Shell','''
float2 p=TexCoord*float2(35,19);
float2 q=frac(p)-.5;
float vein=smoothstep(.46,.5,max(abs(q.x),abs(q.y)))*.095;
float wave=pow(saturate(cos(Clock*2.4-TexCoord.y*8)),9);
return Tint.rgb*(.051+Edge*.87+vein+wave*.096);
''')
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert levels.load_level('/Game/Maps/AlpineValley')
for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors():
    if isinstance(a,u.SkyLight):
        a.root_component.modify()
        a.root_component.set_editor_property('intensity',1.36)
    if isinstance(a,u.DirectionalLight) and a.root_component.intensity>0:
        a.root_component.modify()
        a.root_component.set_editor_property('intensity',3.78)
assert levels.save_current_level()
