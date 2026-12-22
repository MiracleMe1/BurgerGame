"""UE editor only. Seed missing assets once. Existing kitchen layouts and widget trees are user-owned."""
from pathlib import Path
import runpy
import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
tag = ue.Name("Burger.Managed.Start")
paths = ["/Game/ProjectBurger/Maps/L_" + key for key in ("Kitchen", "PerformanceTest")]

def starts():
    return [a for a in actors.get_all_level_actors() if isinstance(a, ue.PlayerStart)]

def of_type(cls):
    return [a for a in actors.get_all_level_actors() if isinstance(a, cls)]

assert ue.BurgerRoom.create_layouts(), "Failed to author WBP screens"
new_kitchen = False
for name in ("HUD", "Shop", "Pause", "Settings", "Result"):
    asset = "/Game/ProjectBurger/UI/WBP_" + name
    assert ue.EditorAssetLibrary.load_blueprint_class(asset), asset

for path in paths:
    if ue.EditorAssetLibrary.does_asset_exist(path):
        assert levels.load_level(path), path
    else:
        assert levels.new_level(path), path
    changed = False
    if not starts():
        start = actors.spawn_actor_from_class(ue.PlayerStart, ue.Vector(-325, 0, 100), ue.Rotator())
        start.set_editor_property("tags", [tag])
        start.set_actor_label("Burger_Start")
        changed = True
    if path == paths[0] and not of_type(ue.BurgerRoom):
        assert not of_type(ue.BurgerFixture), "Partial kitchen present. Restore Kitchen_Scenery before initializing."
        room = actors.spawn_actor_from_class(ue.BurgerRoom, ue.Vector(), ue.Rotator())
        assert room.bake_kitchen(), "Failed to create editable kitchen"
        new_kitchen = True
        changed = True
    if changed:
        assert levels.save_current_level(), path

if new_kitchen:
    tools = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Tools"
    runpy.run_path(str(tools / "InstallStations.py"))

for path in paths:
    assert levels.load_level(path), path
    assert len(starts()) == 1, "Check PlayerStarts manually in " + path
    if path == paths[0]:
        rooms = of_type(ue.BurgerRoom)
        assert len(rooms) == 1, "Expected one Kitchen_Scenery"
        linked = rooms[0].get_editor_property("fixtures")
        assert len(linked) == 6 and all(linked), "Check Kitchen_Scenery Fixtures"
        assert len({str(a.get_editor_property("station_type")) for a in linked}) == 6
        assert rooms[0].get_editor_property("order_sign"), "Order display missing"
        ue.log("BURGER_LAYOUT fixtures=6 lights=" + str(len(of_type(ue.PointLight))) + " widgets=5")
    ue.log("BURGER_MAP " + path + " starts=1 actors=" + str(len(actors.get_all_level_actors())))
ue.log("BURGER_MAPS_OK")
