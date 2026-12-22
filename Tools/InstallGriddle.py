"""Install the authored 190 cm griddle on the existing L_Kitchen grill fixture."""
from pathlib import Path
import unreal as ue

folder = "/Game/ProjectBurger/Griddle"
source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Art" / "Griddle"
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()


def import_asset(filename):
    path = folder + "/" + Path(filename).stem
    if not assets.does_asset_exist(path):
        task = ue.AssetImportTask()
        task.filename = str(source / filename)
        task.destination_path = folder
        task.automated = True
        task.save = True
        if filename.endswith(".fbx"):
            options = ue.FbxImportUI()
            options.automated_import_should_detect_type = False
            options.mesh_type_to_import = ue.FBXImportType.FBXIT_STATIC_MESH
            options.import_mesh = True
            options.import_materials = False
            options.import_textures = False
            data = options.static_mesh_import_data
            data.set_editor_property("combine_meshes", True)
            data.set_editor_property("auto_generate_collision", False)
            data.set_editor_property("generate_lightmap_u_vs", False)
            data.set_editor_property("normal_import_method", ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
            task.options = options
        tools.import_asset_tasks([task])
        ue.log("GRIDDLE_IMPORT " + str(task.imported_object_paths))
    asset = assets.load_asset(path)
    assert asset, path
    return asset


def build_assets():
    tex = import_asset("T_Griddle_BaseColor.png")
    mesh = import_asset("SM_Griddle_190.fbx")
    bounds = mesh.get_bounds()
    ue.log("GRIDDLE_MESH " + str(bounds))
    assert abs(bounds.origin.z - bounds.box_extent.z + 90) < .1
    assert abs(bounds.box_extent.x - 95) < .1 and bounds.origin.y < 0
    path = folder + "/M_Griddle_190"
    existing = assets.does_asset_exist(path)
    mat = assets.load_asset(path) if existing else tools.create_asset(
        "M_Griddle_190", folder, ue.Material, ue.MaterialFactoryNew())
    if not existing:
        tex.set_editor_property("never_stream", True)
        tex.set_editor_property("srgb", True)
        tex.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        assert assets.save_loaded_asset(tex, False)
        edit = ue.MaterialEditingLibrary
        color = edit.create_material_expression(mat, ue.MaterialExpressionTextureSample, -850, -220)
        color.set_editor_property("texture", tex)
        # Reduce glare under the kitchen's four overhead lights.
        contrast = edit.create_material_expression(mat, ue.MaterialExpressionPower, -475, -140)
        contrast.set_editor_property("const_exponent", 1.65)
        assert edit.connect_material_expressions(color, "RGB", contrast, "Base")
        tint = edit.create_material_expression(mat, ue.MaterialExpressionMultiply, -240, -140)
        tint.set_editor_property("const_b", .65)
        assert edit.connect_material_expressions(contrast, "", tint, "A")
        assert edit.connect_material_property(tint, "", ue.MaterialProperty.MP_BASE_COLOR)
        for prop, value, y in [(ue.MaterialProperty.MP_SPECULAR, .1, 80),
                               (ue.MaterialProperty.MP_ROUGHNESS, .82, 200)]:
            node = edit.create_material_expression(mat, ue.MaterialExpressionConstant, -240, y)
            node.set_editor_property("r", value)
            assert edit.connect_material_property(node, "", prop)
        edit.recompile_material(mat)
        assert assets.save_loaded_asset(mat, False)
    if mesh.get_material(0) != mat:
        mesh.set_material(0, mat)
        assert assets.save_loaded_asset(mesh, False)
    return mesh


def load_grill():
    assert levels.load_level("/Game/ProjectBurger/Maps/L_Kitchen")
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    grill, = [a for a in actors.get_all_level_actors() if isinstance(a, ue.BurgerFixture)
              and a.get_editor_property("station_type") == ue.Station.GRILL]
    return grill


def find_body(fixture):
    return next((part for part in fixture.get_components_by_class(ue.StaticMeshComponent)
                 if part.get_editor_property("static_mesh") == mesh), None)


def mount():
    grill.modify()
    body = find_body(grill)
    if not body:
        system = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
        handles = system.k2_gather_subobject_data_for_instance(grill)
        data = ue.SubobjectDataBlueprintFunctionLibrary
        root = next(h for h in handles if data.get_associated_object(data.get_data(h)) == grill.root_component)
        handle, error = system.add_new_subobject(ue.AddNewSubobjectParams(
            parent_handle=root, new_class=ue.StaticMeshComponent))
        body = data.get_associated_object(data.get_data(handle))
        assert body, str(error)
        system.rename_subobject(handle, ue.Text("GriddleBody"))
    body.modify()
    body.set_static_mesh(mesh)
    body.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
    body.set_cast_shadow(False)
    body.set_editor_property("relative_location", ue.Vector())
    body.set_editor_property("relative_rotation", ue.Rotator(yaw=-90))
    body.set_editor_property("relative_scale3d", ue.Vector(1, 1, 1))
    assert body.get_attach_parent() == grill.root_component
    # Preserve the flat hit surface. The imported splash guards and knobs are decorative.
    counter = grill.get_editor_property("counter")
    counter.modify()
    counter.set_visibility(False)
    counter.set_hidden_in_game(True)
    for trim in grill.get_components_by_class(ue.InstancedStaticMeshComponent):
        if not trim.get_name().startswith("Trim_"):
            continue
        trim.modify()
        if trim.get_name() == "Trim_102E49_Round":
            # Three rear lamp sockets share this batch with the old front controls.
            for index in reversed(range(trim.get_instance_count())):
                if trim.get_instance_transform(index, False).translation.x < 0:
                    trim.remove_instance(index)
            assert trim.get_instance_count() == 3
        else:
            trim.set_visibility(False)
            trim.set_hidden_in_game(True)
    assert levels.save_current_level()


mesh = build_assets()
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
grill = load_grill()
if not find_body(grill):
    mount()
    grill = load_grill()
body = find_body(grill)
assert body and body.get_attach_parent() == grill.root_component
assert body.get_collision_enabled() == ue.CollisionEnabled.NO_COLLISION
assert not grill.get_editor_property("counter").is_visible()
ue.log("GRIDDLE_OK " + body.get_path_name() + " " + str(body.get_world_transform()))
