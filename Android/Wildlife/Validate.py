import unreal as u
from pathlib import Path
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
root=Path(__file__).resolve().parents[2]/'Saved'/'AndroidBuild'/'Wild'
query=u.GeometryScript_MeshQueries
for name in ('Wolf','Bear','Boar','Fox','Stag','Bull','Frog','Eagle','Wasp','Butterfly'):
    sm=u.load_asset('/Game/Wildlife/SM_'+name)
    assert sm.get_num_sections(0)==1 and sm.get_material(0).get_name()=='M_'+name
    t=u.load_asset('/Game/Wildlife/T_'+name)
    assert t.blueprint_get_size_x()==1024 and t.get_editor_property('compression_settings')==u.TextureCompressionSettings.TC_HDR
    assert t.get_editor_property('mip_gen_settings')==u.TextureMipGenSettings.TMGS_NO_MIPMAPS
    dm=u.DynamicMesh()
    u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(sm,dm,u.GeometryScriptCopyMeshFromAssetOptions(),u.GeometryScriptMeshReadLOD())
    lines=(root/(name+'.csv')).read_text().splitlines()
    expected=[list(map(float,i.split(','))) for i in lines]
    error=0.
    for j in range(dm.get_triangle_count()):
        valid,*pts=query.get_triangle_positions(dm,j)
        a,b,c,ok=query.get_triangle_u_vs(dm,0,j)
        assert valid and ok
        for p,uv in zip(pts,(a,b,c)):
            k=int(uv.x*1024)+(int(uv.y*t.blueprint_get_size_y())//128)*1024
            assert abs(uv.x*1024-(k%1024+.5))<.001
            assert abs(uv.y*t.blueprint_get_size_y()-(k//1024*128+.5))<.001
            error=max(error,max(abs(i-jj) for i,jj in zip((p.x,p.y,p.z),expected[k])))
    assert error<.002,(name,error)
    u.log('CHECKED %s %d %.6f'%(name,dm.get_triangle_count(),error))
