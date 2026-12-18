import unreal as u,os
assert u.Paths.get_project_file_path().replace('\\','/').endswith('/BambooValley.uproject')
tools=u.AssetToolsHelpers.get_asset_tools()
d='/Game/SpellArt'
root=os.path.dirname(os.path.abspath(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()).rstrip('/\\')))
for i in range(12):
    task=u.AssetImportTask()
    for key,val in dict(automated=True,save=True,filename=os.path.join(root,'Icons','Bag%d.png'%i),destination_path=d,replace_existing=True).items():
        task.set_editor_property(key,val)
    tools.import_asset_tasks([task])
    t=u.load_asset(d+'/Bag%d'%i)
    assert t
    t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
    t.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
    u.EditorAssetLibrary.save_loaded_asset(t)
