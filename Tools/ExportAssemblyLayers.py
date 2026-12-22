"""Extract five playable layers from the display burger without editing either source blend."""
from pathlib import Path
from math import sin, cos, pi
from mathutils import Vector
import bpy

folder = Path(__file__).resolve().parents[1] / 'Art' / 'Assembly'
bpy.ops.wm.open_mainfile(filepath=str(folder / 'SM_Assembly.blend'))
sample = bpy.data.collections['09   Sample burger']
# Pixel indices in the shared 4 x 8 Assembly atlas.
colors = {'Bun':20, 'Crumb':21, 'Patty':16, 'Grill':24, 'Milk':12, 'Cheddar':22, 'Herb':23, 'Leaf':15}
layers = {
    'Heel': ('Bun heel','Crumb'),
    'Beef': ('Grilled patty','Sear'),
    'Cheddar': ('Cheddar slice',),
    'Lettuce': ('Lettuce',),
    'Crown': ('Sesame crown','Sesame'),
}
components = {name:[part for part in sample.objects if part.name.startswith(prefix)]
              for name,prefix in layers.items()}
for name, parts in components.items():
    assert parts, name
    bpy.ops.object.select_all(action='DESELECT')
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.convert(target='MESH')
    if len(parts)>1:
        bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = obj.data.name = 'SM_Layer' + name
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    mesh = obj.data
    # The game's layer poses scale a 100 cm primitive around its centre.
    low,high = [Vector([fn(v.co[i] for v in mesh.vertices) for i in range(3)]) for fn in (min,max)]
    mid = (low+high)*.5
    for v in mesh.vertices:
        v.co = Vector([(v.co[i]-mid[i])*100/(high[i]-low[i]) for i in range(3)])
    uv = mesh.uv_layers.new(name='Palette')
    for face in mesh.polygons:
        index = colors[mesh.materials[face.material_index].name]
        for j,k in enumerate(face.loop_indices):
            angle = 2*pi*j/len(face.loop_indices)
            uv.data[k].uv = ((index%4+.5+.25*cos(angle))/4,(index//4+.5+.25*sin(angle))/8)
        face.material_index = 0
    mesh.materials.clear()
    mesh.materials.append(bpy.data.materials['Bun'])
    mesh.update()
    bpy.ops.export_scene.fbx(filepath=str(folder/(obj.name+'.fbx')), use_selection=True, object_types={'MESH'},
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', axis_forward='Y', axis_up='Z',
        use_space_transform=False, mesh_smooth_type='FACE', use_triangles=True, bake_anim=False, add_leaf_bones=False)
