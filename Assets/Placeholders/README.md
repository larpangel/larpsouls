# LS_TestSword — original disposable game mesh

A deliberately plain low-poly visual placeholder for the first sword technique test. No reference image, game rip, marketplace assets, textures, or copyrighted music was incorporated. The shape is independently generated and editable with the supplied Blender script.

- `LS_TestSword.gltf`: self-contained textual glTF with embedded geometry buffer; preferred for UE5.9 Interchange. Metres and glTF-standard Y-up.
- `LS_TestSword.obj` + `LS_TestSword.mtl`: simple static mesh fallback, authoring coordinates in centimetres and Z-up. Import scale may need adjustment depending on format pipeline.
- Grip-origin pivot; 106 triangles, 61 authoring vertices (formats may duplicate for flat normals), three named material slots: `M_LS_Blade`, `M_LS_Fittings`, `M_LS_Grip`. Visual bounding height is 1.08 m. No animations, rig, collision or gameplay stats baked in. Material/mesh can be replaced independently.

## Unreal import — not yet performed

Use Content Browser → Add/Import and import the glTF through [Epic's Interchange pipeline](https://dev.epicgames.com/documentation/unreal-engine/importing-assets-using-interchange-in-unreal-engine) as a static mesh. Place it in a separate Larpsouls prototype folder. Verify a roughly 108 UE-unit visual height (UE units are centimetres), hand-grip pivot and three slots before using it. Do not overwrite existing template assets. Attach the visual mesh to a dedicated right-hand socket or weapon holder; adjust orientation and offset in the editor. Avoid character collision until the separate gameplay trace is designed and tested. For the sword charge, replace the blade slot with a dynamic material whose emissive intensity follows the approved charge timeline; no glowing guard/hilt or persistent baked emission.

## Reproduce and validate

```sh
blender -b -t 1 --factory-startup --python AssetTools/generate_test_sword.py
blender -b -t 2 --factory-startup --python AssetTools/validate_test_sword.py
```

Cloud Blender 4.3.2 generated both formats, reimported each, checked 106 triangles, the 3 material slots, grip origin, dimensions, and manifold geometry per material group. CPU Cycles render inspected: straight silver-toned blade, abstract crossguard, dark simple grip. No Unreal import or socket playtest yet. The mesh does not define physical construction or any weapon performance. The generator is the editable source of truth, and its output is text (no Git LFS).
