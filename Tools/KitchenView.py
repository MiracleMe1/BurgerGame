"""Frame the kitchen in a running editor without changing the map or the PlayerStart."""
import unreal as ue

editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
if editor.get_editor_world().get_name() == "L_Kitchen":
    editor.set_level_viewport_camera_info(ue.Vector(-480, -70, 250), ue.Rotator(roll=0, pitch=-16, yaw=13))
    ue.log("BURGER_KITCHEN_VIEW " + str(editor.get_level_viewport_camera_info()))
