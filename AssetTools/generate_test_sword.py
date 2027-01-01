"""Generate a deliberately simple, original blade-shaped game placeholder.
Run with Blender 4.3+:
  blender -b -t 1 --factory-startup --python AssetTools/generate_test_sword.py
This is a visual asset only; it does not define damage, physical construction,
collision, crafting, animation, or final character art.
"""
from pathlib import Path
import base64
import json
import math
import bpy
import bmesh

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "Assets" / "Placeholders"
OUT.mkdir(parents=True, exist_ok=True)

bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 1.0

vertices, faces, materials = [], [], []

def cm_point(x,y,z):
    return (x/100,y/100,z/100)

def polygon_ring(z, radius_x, radius_y, sides):
    return [cm_point(radius_x*math.cos(2*math.pi*i/sides),
                     radius_y*math.sin(2*math.pi*i/sides),z)
            for i in range(sides)]

def face(indices,material):
    faces.append(tuple(indices)); materials.append(material)

def ring_solid(rings, material, top_tip=None):
    count=len(rings[0])
    assert all(len(r)==count for r in rings)
    start=len(vertices)
    for ring in rings:vertices.extend(ring)
    face([start+i for i in reversed(range(count))],material)
    for row in range(len(rings)-1):
        a=start+row*count;b=a+count
        for i in range(count):
            j=(i+1)%count
            face([a+i,a+j,b+j,b+i],material)
    a=start+(len(rings)-1)*count
    if top_tip is None:
        face([a+i for i in range(count)],material)
    else:
        tip=len(vertices);vertices.append(cm_point(*top_tip))
        for i in range(count):
            face([a+i,a+(i+1)%count,tip],material)

# Z-up in the authoring scene; grip center at (0,0,0).
# Geometry is intentionally abstract and low-poly, not real-world dimensions/engineering.
ring_solid([polygon_ring(8,2.6,.8,4),polygon_ring(78,1.7,.65,4)],0,top_tip=(0,0,91))

# simple faceted guard, grip and cap. Distinct material slots enable a charge pulse.
def guard_ring(z,w,d):
    return [cm_point(-w,-d,z),cm_point(w,-d,z),cm_point(w,d,z),cm_point(-w,d,z)]
ring_solid([guard_ring(5,8.0,1.3),guard_ring(7,9.0,1.5),guard_ring(9,7.8,1.15)],1)
ring_solid([polygon_ring(-13,1.35,1.2,8),polygon_ring(4.8,1.3,1.15,8)],2)
ring_solid([polygon_ring(-17,1.5,1.25,8),polygon_ring(-15,2.0,1.6,8),polygon_ring(-13,1.5,1.2,8)],1)

mesh=bpy.data.meshes.new("LS_TestSword")
mesh.from_pydata(vertices,[],faces)
mesh.update()
assert not mesh.validate(verbose=True)
obj=bpy.data.objects.new("LS_TestSword",mesh)
bpy.context.collection.objects.link(obj)
bpy.context.view_layer.objects.active=obj
obj.select_set(True)

def material(name,color,metallic,roughness):
    m=bpy.data.materials.new(name);m.use_nodes=True;m.diffuse_color=(*color,1.0)
    node=m.node_tree.nodes.get("Principled BSDF")
    node.inputs["Base Color"].default_value=(*color,1.0)
    node.inputs["Metallic"].default_value=metallic
    node.inputs["Roughness"].default_value=roughness
    # No baked emission: in Unreal, replace this with a dynamic material instance.
    return m
for m in (material("M_LS_Blade",(.50,.56,.61),.8,.32),
          material("M_LS_Fittings",(.24,.23,.18),.7,.45),
          material("M_LS_Grip",(.09,.085,.075),.0,.85)):
    obj.data.materials.append(m)
for p,index in zip(obj.data.polygons,materials):p.material_index=index

bm=bmesh.new();bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
bmesh.ops.triangulate(bm,faces=list(bm.faces))
assert all(e.is_manifold for e in bm.edges),"Non-manifold test geometry"
assert all(f.calc_area()>1e-10 for f in bm.faces),"Degenerate triangle"
bm.to_mesh(mesh);bm.free();mesh.update()
assert tuple(obj.location)==(0,0,0)
assert mesh.materials[0].name=="M_LS_Blade"

# Keep a text-only glTF with embedded buffer; avoids any Git LFS upload.
# Blender exports standardized glTF Y-up coordinates in metres, no textures or external assets.
tmp=OUT/"LS_TestSword.gltf"
bpy.ops.export_scene.gltf(filepath=str(tmp),export_format="GLTF_SEPARATE",
                          use_selection=True,export_yup=True,export_animations=False)
gltf=json.loads(tmp.read_text())
for b in gltf.get("buffers",[]):
    uri=b.get("uri","")
    if uri.startswith("data:"):continue
    binfile=(OUT/uri).resolve()
    assert binfile.parent==OUT.resolve() and binfile.suffix==".bin"
    raw=binfile.read_bytes();assert len(raw)==b["byteLength"]
    b["uri"]="data:application/octet-stream;base64,"+base64.b64encode(raw).decode("ascii")
    binfile.unlink()
assert not gltf.get("images") and not gltf.get("textures")
tmp.write_text(json.dumps(gltf,indent=2)+"\n")

# Wavefront fallback in centimetres (Z up). Geometry only, materials separate.
p=OUT/"LS_TestSword.obj";mtl=OUT/"LS_TestSword.mtl"
mats=[m.name for m in mesh.materials]
lines=["# Original Larpsouls placeholder; units centimetres, Z up; pivot at grip origin","mtllib LS_TestSword.mtl","o LS_TestSword"]
for v in mesh.vertices:
    lines.append("v %.5f %.5f %.5f"%tuple(v.co*100))
# Per-face flat normals keep material/shading stable for a disposable asset.
for poly in mesh.polygons:
    lines.append("vn %.6f %.6f %.6f"%tuple(poly.normal))
current=None
for idx,poly in enumerate(mesh.polygons,1):
    m=mats[poly.material_index]
    if m!=current:lines.append("usemtl "+m);current=m
    lines.append("f "+" ".join(f"{vi+1}//{idx}" for vi in poly.vertices))
p.write_text("\n".join(lines)+"\n")
mtl.write_text("# Placeholder material slots\nnewmtl M_LS_Blade\nKd .50 .56 .61\nKs .70 .70 .70\nNs 68\n\nnewmtl M_LS_Fittings\nKd .24 .23 .18\nKs .45 .45 .45\nNs 30\n\nnewmtl M_LS_Grip\nKd .09 .085 .075\nKs .06 .06 .06\nNs 8\n")
print(f"PASS GENERATED {len(mesh.vertices)} vertices, {len(mesh.polygons)} triangles, {len(mats)} material slots, origin grip")
print(f"glTF: {tmp.stat().st_size} bytes; OBJ: {p.stat().st_size} bytes")
