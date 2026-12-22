"""Blender background script. Build in cm, facing -Y, with the doorway at the origin."""
from pathlib import Path
from math import pi, sin, cos
import bpy
import bmesh
from mathutils import Vector, Matrix

out = Path(__file__).resolve().parents[1] / "Art" / "ColdRoom"
out.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = .01
palette = "112940 244765 397793 64ADB9 AFCFD8 D6EBEB FFF0CD FFA832 23C8CA 70FAFF 116EA6 091A30 C8344B FF6773 FF9D95 7491A2".split()
navy, shadow, sea, blue, ice, white, milk, gold, teal, glow, azure, black, beef, pink, fat, zinc = range(16)

def color(h):
    def linear(c):
        return c/12.92 if c<.04045 else ((c+.055)/1.055)**2.4
    return [linear(v/255) for v in bytes.fromhex(h)]+[1.]

pixels = [color(h) for h in palette]
tex = bpy.data.images.new("T_ColdRoom_BaseColor", width=128, height=128, alpha=False, float_buffer=True)
tex.pixels[:] = [c for y in range(128) for x in range(128) for c in pixels[y//32*4+x//32]]
tex.file_format = 'PNG'
tex.filepath_raw = str(out / 'T_ColdRoom_BaseColor.png')
tex.save()
tex = bpy.data.images.load(tex.filepath_raw, check_existing=False)
material = bpy.data.materials.new('M_ColdRoom')
material.use_nodes = True
sample = material.node_tree.nodes.new('ShaderNodeTexImage')
sample.image = tex
material.node_tree.links.new(sample.outputs['Color'], material.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])

def shape(pos, size, tint, bevel=0, sides=0, rot=0, front=False):
    part = bmesh.new()
    if sides:
        bmesh.ops.create_cone(part, cap_ends=True, cap_tris=False, segments=sides, radius1=.5, radius2=.5, depth=1)
    else:
        bmesh.ops.create_cube(part, size=1)
    bmesh.ops.scale(part, vec=Vector(size), verts=list(part.verts))
    if bevel:
        bmesh.ops.bevel(part, geom=list(part.edges)+list(part.verts), offset=bevel, segments=1, affect='EDGES', clamp_overlap=True)
    matrix = Matrix.Translation(pos) @ Matrix.Rotation(rot, 4, 'Y')
    if front:
        matrix @= Matrix.Rotation(pi/2, 4, 'X')
    verts = {v:bm.verts.new(matrix @ v.co) for v in part.verts}
    for f in part.faces:
        bm.faces.new([verts[v] for v in f.verts]).material_index = tint
    part.free()

def disc(x,y,z,r,d,t):
    shape((x,y,z),(2*r,2*r,d),t,.35,24,front=True)

def export(name):
    data = bpy.data.meshes.new(name)
    bm.to_mesh(data)
    bm.clear()
    obj = bpy.data.objects.new(name,data)
    scene.collection.objects.link(obj)
    data.materials.append(material)
    uv = data.uv_layers.new(name='Palette')
    for face in data.polygons:
        i = face.material_index
        for k,j in enumerate(face.loop_indices):
            a = k*2*pi/len(face.loop_indices)
            uv.data[j].uv = ((i%4+.5+.27*cos(a))/4,(i//4+.5+.27*sin(a))/4)
        face.material_index = 0
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')), use_selection=True, object_types={'MESH'},
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', axis_forward='Y', axis_up='Z',
        use_space_transform=False, mesh_smooth_type='FACE', use_triangles=True, bake_anim=False,
        path_mode='COPY', embed_textures=True, add_leaf_bones=False)
    print(name, len(data.loop_triangles), 'triangles', obj.dimensions[:])

bm = bmesh.new()
# Insulated shell, coved floor and header.
shape((0,126,267),(360,252,18),blue,3)
shape((0,244,130),(360,16,260),sea,2)
shape((0,125,1),(356,248,2),shadow,.6)
shape((0,8,241),(360,16,54),navy,2)
shape((0,-2,242),(236,5,43),teal,2)
shape((0,-5,242),(230,3,38),navy,1)
for x in range(-140,141,28):
    shape((x,235,130),(27,3,255),ice,.85)
for y in range(12,175,12):
    shape((0,y,2.1),(135,2,.3),zinc)
for s in [-1,1]:
    shape((s*172,126,130),(16,252,260),blue,2)
    for y in range(22,231,32):
        shape((s*164,y,131),(3,31,246),ice,.7)
        shape((s*180,y,131),(2,31,246),sea,.6)
    shape((s*130,8,108),(100,16,216),ice,2)
    shape((s*133,-.7,108),(83,3,205),blue,1.2)
    shape((s*176,-1,133),(8,8,264),shadow,1.2)
    shape((s*80,5,106),(6,23,211),navy,1)
    shape((s*130,-2,24),(96,4,37),shadow,1)
    shape((s*130,-3,52),(94,3,5),gold,.8)
    for z in range(168,201,7):
        shape((s*132,-3,z),(55,3,4),shadow,.9)
    for z in (65,144):
        shape((s*159,126,z),(10,216,8),shadow,1)
        shape((s*153,126,z),(3,216,3),gold,.5)
    disc(s*146,-1,242,15,4,black)
    disc(s*146,-4,242,11,3,glow)
    shape((s*77,128,257),(13,158,4),navy,1)
    shape((s*77,128,254),(9,151,3),glow,.8)
    # Evaporator fans.
    disc(s*59,221,207,29,24,shadow)
    disc(s*59,208,207,25,3,navy)
    for k in range(6):
        a=k*pi/3
        shape((s*59+14*sin(a),205,207+14*cos(a)),(10,4,18),blue,1,rot=a+.35)
    disc(s*59,202,207,6,5,zinc)
    for x in (-17,-9,0,9,17):
        shape((s*59+x,200,207),(1,2,2*(25**2-x*x)**.5),ice)
    shape((s*126,206,89),(6,55,178),navy,1)
    shape((s*126,177,89),(6,4,178),ice,1)
for z in (18,69,120,172):
    shape((0,207,z),(252,59,6),shadow,1)
    shape((0,177,z),(252,3,5),teal,1)
    shape((0,175,z),(39,1,4),gold,.32)
for z in (72,123):
    for x in (-84,0,84):
        shape((x,205,z+2),(78,46,4),zinc,1)
        shape((x,182,z+4),(78,3,8),white,.9)
        for j in (-1,1):
            for i in range(4):
                h=z+7+7*i
                shape((x+j*18,203,h),(33,33,6.8),beef if i%2 else pink,1.05,16)
                shape((x+j*18,203,h+3.4),(31,31,.6),fat,0,16)
            for dx,dy in ((3,7),(-9,2),(0,-5),(7,-6),(-4,-8)):
                shape((x+j*18+dx,203+dy,z+31.9),(3,2,.5),pink,0,6)
for x in (-90,-30,30,90):
    shape((x,208,41),(55,48,39),azure,2)
    shape((x,208,60),(57,49,5),teal,1)
    shape((x,183,43),(22,2,8),navy,.6)
export("SM_ColdRoom")

# Two sliding insulated leaves with matching snowflake badges.
for s,side in [(-1,"Left"),(1,"Right")]:
    x=41*s
    shape((x,-11,107),(82,12,214),navy,2)
    shape((x,-17,107),(78,4,208),white,1.6)
    shape((x,-19,110),(70,3,182),ice,1.3)
    shape((x,-21,31),(70,2,17),zinc,.8)
    shape((x,-21,184),(70,2,7),teal,.7)
    disc(x,-21,140,30,4,navy)
    disc(x,-24,140,26,3,azure)
    for k in range(6):
        a=k*pi/3
        shape((x+11*sin(a),-26,140+11*cos(a)),(3,2,23),white,.4,rot=a)
        for j in (-1,1):
            shape((x+16*sin(a)+j*3*cos(a),-26,140+16*cos(a)-j*3*sin(a)),(2.5,2,10),white,.4,rot=a+j*.8)
    for z in (66,104):
        shape((s*12,-24,z),(9,10,7),navy,1)
    shape((s*12,-30,85),(6,7,44),gold,1.6)
    export("SM_ColdDoor"+side)
bm.free()
tex.pack()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'ColdRoom.blend'))
