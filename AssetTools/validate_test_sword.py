"""Check both interchange versions in stock Blender, render a small QA preview."""
from pathlib import Path
import bpy, bmesh
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/"Assets"/"Placeholders"
QA=ROOT/"asset-qa"
QA.mkdir(exist_ok=True)
def clean():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
def validate(label):
    meshes=[o for o in bpy.context.scene.objects if o.type=='MESH']
    assert len(meshes)==1, (label, len(meshes))
    o=meshes[0]
    assert len(o.data.polygons)==106,(label,len(o.data.polygons))
    names={m.name.split('.')[0] for m in o.data.materials}
    assert names=={'M_LS_Blade','M_LS_Fittings','M_LS_Grip'},names
    coords=[o.matrix_world@v.co for v in o.data.vertices]
    mins=[min(p[i] for p in coords) for i in range(3)]
    maxs=[max(p[i] for p in coords) for i in range(3)]
    assert abs(mins[2]+.17)<.001 and abs(maxs[2]-.91)<.001,(label,mins,maxs)
    assert o.location.length<.001,(label,o.location)
    # Interchange primitives split hard-normal vertices. Validate each
    # material group separately to avoid welding distinct contacting parts.
    for mat_index in range(len(o.data.materials)):
        bm=bmesh.new();bm.from_mesh(o.data)
        bmesh.ops.delete(bm,geom=[f for f in bm.faces if f.material_index!=mat_index],context='FACES')
        bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=1e-6)
        assert bm.faces and all(e.is_manifold for e in bm.edges),(label,mat_index)
        bm.free()
    print(f"PASS IMPORT {label}: 106 triangles, 3 slots, grip origin, {maxs[2]-mins[2]:.2f} m visual height")
    return o
clean()
bpy.ops.import_scene.gltf(filepath=str(OUT/"LS_TestSword.gltf"))
validate("glTF")
clean()
bpy.ops.wm.obj_import(filepath=str(OUT/"LS_TestSword.obj"),global_scale=.01,forward_axis='NEGATIVE_Y',up_axis='Z')
obj=validate("OBJ")
# Render from glTF with the correct metre-based material setup and neutral lighting.
clean()
bpy.ops.import_scene.gltf(filepath=str(OUT/"LS_TestSword.gltf"))
obj=validate("glTF render")
scene=bpy.context.scene
scene.render.engine='CYCLES';scene.cycles.device='CPU';scene.cycles.samples=20;scene.cycles.use_denoising=False
scene.render.resolution_x=620;scene.render.resolution_y=840;scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.filepath=str(QA/"LS_TestSword.png")
scene.world.color=(.08,.08,.08)
bpy.ops.object.camera_add(location=(1.15,-2.3,.68))
camera=bpy.context.object;camera.rotation_euler=(Vector((0,0,.37))-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.type='ORTHO';camera.data.ortho_scale=1.34
scene.camera=camera
def light(name,location,power,size):
    bpy.ops.object.light_add(type='AREA',location=location)
    o=bpy.context.object;o.name=name;o.data.energy=power;o.data.shape='DISK';o.data.size=size
    o.rotation_euler=(Vector((0,0,.37))-o.location).to_track_quat('-Z','Y').to_euler()
light("Key",(1.0,-1.0,1.3),120,1.05)
light("Fill",(-1.2,-.4,.4),90,.8)
light("Rim",(.1,.7,.8),95,.75)
bpy.ops.render.render(write_still=True)
print("QA render saved")
