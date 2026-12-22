"""UE editor migration for the playable assembly bench and walk-in freezer."""
from pathlib import Path
import unreal as ue

art = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Art"
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)


def load(group, name, ext):
    folder = "/Game/ProjectBurger/" + group
    path = folder + "/" + name
    if not assets.does_asset_exist(path):
        task = ue.AssetImportTask()
        task.filename = str(art / group / (name + ext))
        task.destination_path = folder
        task.automated = True
        task.save = True
        if ext == ".fbx":
            options = ue.FbxImportUI()
            options.automated_import_should_detect_type = False
            options.mesh_type_to_import = ue.FBXImportType.FBXIT_STATIC_MESH
            options.import_mesh = True
            options.import_materials = options.import_textures = False
            data = options.static_mesh_import_data
            data.set_editor_property("combine_meshes", True)
            data.set_editor_property("auto_generate_collision", False)
            data.set_editor_property("generate_lightmap_u_vs", False)
            data.set_editor_property("normal_import_method", ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
            task.options = options
        tools.import_asset_tasks([task])
    obj = assets.load_asset(path)
    assert obj, path
    return obj


def palette(group):
    folder = "/Game/ProjectBurger/" + group
    name = "M_" + group
    path = folder + "/" + name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    tex = load(group, "T_" + group + "_BaseColor", ".png")
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    assert assets.save_loaded_asset(tex, False)
    mat = tools.create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    edit = ue.MaterialEditingLibrary
    color = edit.create_material_expression(mat, ue.MaterialExpressionTextureSample, -820, -150)
    color.set_editor_property("texture", tex)
    contrast = edit.create_material_expression(mat, ue.MaterialExpressionPower, -480, -150)
    contrast.set_editor_property("const_exponent", 1.45)
    assert edit.connect_material_expressions(color, "RGB", contrast, "Base")
    tint = edit.create_material_expression(mat, ue.MaterialExpressionMultiply, -240, -150)
    tint.set_editor_property("const_b", .72)
    assert edit.connect_material_expressions(contrast, "", tint, "A")
    assert edit.connect_material_property(tint, "", ue.MaterialProperty.MP_BASE_COLOR)
    for prop, value, y in [(ue.MaterialProperty.MP_SPECULAR, .12, 80),
                           (ue.MaterialProperty.MP_ROUGHNESS, .8, 200)]:
        node = edit.create_material_expression(mat, ue.MaterialExpressionConstant, -240, y)
        node.set_editor_property("r", value)
        assert edit.connect_material_property(node, "", prop)
    edit.recompile_material(mat)
    assert assets.save_loaded_asset(mat, False)
    return mat


def mesh(group, name):
    obj = load(group, "SM_" + name, ".fbx")
    mat = palette(group)
    if obj.get_material(0) != mat:
        obj.set_material(0, mat)
        assert assets.save_loaded_asset(obj, False)
    ue.log("STATION_BOUNDS " + name + " " + str(obj.get_bounds()))
    return obj


def fixtures():
    assert levels.load_level("/Game/ProjectBurger/Maps/L_Kitchen")
    roles = {a.get_editor_property("station_type"): a for a in actors.get_all_level_actors()
             if isinstance(a, ue.BurgerFixture)}
    assert len(roles) == 6
    return roles[ue.Station.STACK], roles[ue.Station.SUPPLY]


def component(actor, obj):
    return next((part for part in actor.get_components_by_class(ue.StaticMeshComponent)
                 if part.get_editor_property("static_mesh") == obj), None)


def attach(actor, obj, name, yaw):
    body = component(actor, obj)
    if not body:
        system = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
        handles = system.k2_gather_subobject_data_for_instance(actor)
        data = ue.SubobjectDataBlueprintFunctionLibrary
        root = next(h for h in handles if data.get_associated_object(data.get_data(h)) == actor.root_component)
        handle, error = system.add_new_subobject(ue.AddNewSubobjectParams(
            parent_handle=root, new_class=ue.StaticMeshComponent))
        body = data.get_associated_object(data.get_data(handle))
        assert body, str(error)
        system.rename_subobject(handle, ue.Text(name))
    body.modify()
    body.set_static_mesh(obj)
    body.set_cast_shadow(False)
    body.set_mobility(ue.ComponentMobility.MOVABLE)
    body.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
    body.set_editor_property("relative_location", ue.Vector())
    body.set_editor_property("relative_rotation", ue.Rotator(yaw=yaw))
    body.set_editor_property("relative_scale3d", ue.Vector(1, 1, 1))


def retire_trim(actor):
    actor.modify()
    for part in [actor.get_editor_property("counter")] + list(actor.get_components_by_class(ue.InstancedStaticMeshComponent)):
        if part == actor.get_editor_property("counter") or part.get_name().startswith("Trim_"):
            part.modify()
            part.set_visibility(False)
            part.set_hidden_in_game(True)


assembly = mesh("Assembly", "Assembly_128")
# The tray contents and animated layers use ISMs, unlike the rigid bench.
surface = assembly.get_material(0)
if not surface.get_editor_property("used_with_instanced_static_meshes"):
    surface.set_editor_property("used_with_instanced_static_meshes", True)
    ue.MaterialEditingLibrary.recompile_material(surface)
    assert assets.save_loaded_asset(surface, False)
shell = mesh("ColdRoom", "ColdRoom")
left, right = [mesh("ColdRoom", "ColdDoor" + side) for side in ("Left", "Right")]
assert abs(assembly.get_bounds().box_extent.x-66.6) < .1
assert abs(assembly.get_bounds().origin.z-assembly.get_bounds().box_extent.z+90) < .1
# Both FBXs are authored with Y forward. Locate the front by the pulls and the rear wall.
bench_yaw = 0 if assembly.get_bounds().origin.x < 0 else 180
room_yaw = 0 if shell.get_bounds().origin.y < 0 else 180
assert (left.get_bounds().origin.x < 0) == (room_yaw == 0)
stack, cold = fixtures()
room, = [actor for actor in actors.get_all_level_actors() if isinstance(actor, ue.BurgerRoom)]
ingredients = [mesh("Assembly", "Layer" + layer) for layer in ("Heel", "Beef", "Cheddar", "Lettuce", "Crown")]
for ingredient in ingredients:
    extent = ingredient.get_bounds().box_extent
    assert all(abs(x-50)<.1 for x in (extent.x,extent.y,extent.z)), ingredient
room.modify()
room.set_editor_property("assembly_ingredients", ingredients)
retire_trim(stack)
attach(stack, assembly, "AssemblyBody", bench_yaw)
retire_trim(cold)
cold.set_actor_label("06_ColdRoom")
cold.set_actor_location_and_rotation(ue.Vector(-195, -335, 0), ue.Rotator(), False, True)
for obj, name in [(shell, "ColdRoomBody"), (left, "ColdDoorLeft"), (right, "ColdDoorRight")]:
    attach(cold, obj, name, room_yaw)
counter = cold.get_editor_property("counter")
counter.set_editor_property("relative_location", ue.Vector(0, -205, 87))
counter.set_editor_property("relative_scale3d", ue.Vector(2.52, .60, 1.74))
label = cold.get_editor_property("label")
label.modify()
label.set_editor_property("relative_location", ue.Vector(0, 8, 234))
label.set_editor_property("relative_rotation", ue.Rotator(yaw=90))
label.set_world_size(20)
label.set_text(ue.Text("COLD ROOM    -18 C"))
assert levels.save_current_level()
stack, cold = fixtures()
room, = [actor for actor in actors.get_all_level_actors() if isinstance(actor, ue.BurgerRoom)]
assert list(room.get_editor_property("assembly_ingredients")) == ingredients
for actor, obj in [(stack, assembly), (cold, shell), (cold, left), (cold, right)]:
    part = component(actor, obj)
    assert part and part.get_attach_parent() == actor.root_component
    assert part.get_collision_enabled() == ue.CollisionEnabled.NO_COLLISION
    ue.log("STATION_MOUNT " + part.get_path_name() + " " + str(part.get_world_transform()))
ue.log("STATIONS_OK")
