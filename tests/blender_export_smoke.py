# SPDX-License-Identifier: GPL-3.0-or-later
"""Run inside Blender background mode, then validate with native CLI."""
import bpy
import sys
from pathlib import Path
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/"tools/blender"))
import retrogiva_exporter as rg
rg.register()
try:
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    bpy.ops.mesh.primitive_cube_add()
    room = bpy.context.object
    room.name = "Room"
    assert "FINISHED" in bpy.ops.retrogiva.tag(kind="room")
    room["rg_id"] = "room_a"
    bpy.ops.mesh.primitive_cube_add(location=(2,0,0))
    door = bpy.context.object
    door.name = "Door"
    assert "FINISHED" in bpy.ops.retrogiva.tag(kind="door")
    door["rg_id"] = "door_a"
    door["rg_room"] = "room_a"
    door["rg_key"] = "red"
    # Textured visible surface with independently authored second UV layer.
    bpy.ops.mesh.primitive_plane_add(size=6, location=(0,0,-1))
    floor = bpy.context.object
    floor.name = "LightmappedFloor"
    assert "FINISHED" in bpy.ops.retrogiva.tag(kind="render")
    floor["rg_room"] = "room_a"
    uv0 = floor.data.uv_layers[0]
    uv0.name = "Diffuse"
    uv1 = floor.data.uv_layers.new(name="Lightmap")
    for i, loop in enumerate(uv0.data):
        uv1.data[i].uv = (loop.uv[0]*0.5+0.25, loop.uv[1]*0.5+0.25)
    mat = bpy.data.materials.new("RG_LM_Floor")
    mat.use_nodes = True
    floor.data.materials.append(mat)
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Metallic"].default_value = 0
    image = bpy.data.images.new("Diffuse", width=4, height=4, alpha=False)
    image.pixels[:] = [v for i in range(16) for v in ((0.8,0.5,0.2,1.0) if (i//4+i%4)%2 else (0.3,0.2,0.1,1.0))]
    image.pack()
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = image
    uv = nodes.new("ShaderNodeUVMap")
    uv.uv_map = "Diffuse"
    links.new(uv.outputs["UV"], tex.inputs["Vector"])
    links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    light = bpy.data.images.new("BakedLight", width=4, height=4, alpha=False)
    light.colorspace_settings.name = "Non-Color"
    light.pixels[:] = [v for i in range(16) for v in ((0.85,0.85,0.85,1.0) if i%4<2 else (0.25,0.25,0.25,1.0))]
    light.pack()
    lm = nodes.new("ShaderNodeTexImage")
    lm.image = light
    uv = nodes.new("ShaderNodeUVMap")
    uv.uv_map = "Lightmap"
    links.new(uv.outputs["UV"], lm.inputs["Vector"])
    group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
    group.interface.new_socket(name="Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    gn = nodes.new("ShaderNodeGroup")
    gn.node_tree = group
    links.new(lm.outputs["Color"], gn.inputs["Occlusion"])
    # Duplicate door as a mirrored shared mesh instance.
    mirror = door.copy()
    mirror.data = door.data
    bpy.context.collection.objects.link(mirror)
    mirror.name = "MirroredDoor"
    mirror["rg_id"] = "door_b"
    mirror.location.x = -2
    mirror.scale.x = -1
    bpy.ops.object.empty_add(location=(0,-5,2))
    spawn = bpy.context.object
    assert "FINISHED" in bpy.ops.retrogiva.tag(kind="player_spawn")
    spawn["rg_room"] = "room_a"
    # Blender local -Z mapped by export; look toward origin with Z-up.
    from mathutils import Vector
    spawn.rotation_euler = (Vector((0,0,0))-spawn.location).to_track_quat("-Z", "Y").to_euler()
    assert "FINISHED" in bpy.ops.retrogiva.validate()
    dest = Path(sys.argv[sys.argv.index("--")+1]).resolve()
    assert "FINISHED" in bpy.ops.retrogiva.export_glb(filepath=str(dest))
    assert dest.is_file()
    # Explicit RGB atlas with exact asymmetric bytes, no Blender color conversion.
    import struct, zlib
    def chunk(kind,data):
        return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)
    png=dest.with_name("rgb-atlas.png")
    pixels=bytes((255,32,16, 16,192,240, 64,128,32, 240,16,128))
    png.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",2,2,8,2,0,0,0))+
                    chunk(b"IDAT",zlib.compress(b"\x00"+pixels[:6]+b"\x00"+pixels[6:]))+chunk(b"IEND",b""))
    mat["rg_lightmap_png"]=str(png)
    assert "FINISHED" in bpy.ops.retrogiva.export_glb(filepath=str(dest.with_name("rgb-smoke.glb")))
    # Independent minimal two-room fixture, retaining the original M3 smoke.
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for name,x in (("room_a",0),("room_b",2)):
        bpy.ops.mesh.primitive_cube_add(location=(x,0,0))
        obj=bpy.context.object
        assert "FINISHED" in bpy.ops.retrogiva.tag(kind="room")
        obj["rg_id"]=name
    import math
    bpy.ops.mesh.primitive_plane_add(size=1,location=(1,0,0),rotation=(0,math.pi/2,0))
    obj=bpy.context.object
    assert "FINISHED" in bpy.ops.retrogiva.tag(kind="portal")
    obj["rg_id"]="portal_ab"
    obj["rg_room"]="room_a"
    obj["rg_room_to"]="room_b"
    assert "FINISHED" in bpy.ops.retrogiva.export_glb(filepath=str(dest.with_name("portal-smoke.glb")))
    bpy.ops.object.empty_add(location=(0,0,0))
    lamp=bpy.context.object
    assert "FINISHED" in bpy.ops.retrogiva.tag(kind="point_light")
    lamp["rg_id"]="lamp_a"
    lamp["rg_room"]="room_a"
    lamp["rg_light_radius"]=3.0
    lamp["rg_light_r"]=1.0
    lamp["rg_light_g"]=0.5
    lamp["rg_light_b"]=0.25
    lamp["rg_light_motion"]="pulse"
    assert "FINISHED" in bpy.ops.retrogiva.export_glb(filepath=str(dest.with_name("lights-smoke.glb")))
    # Explicit collision floor in existing two-room fixture, invisible by default.
    bpy.ops.mesh.primitive_plane_add(size=1,location=(0,0,-.8))
    collider=bpy.context.object
    assert "FINISHED" in bpy.ops.retrogiva.tag(kind="collision")
    collider["rg_id"]="floor_collision"
    collider["rg_room"]="room_a"
    # Shared mirrored instance, distinct authored ID.
    mirror=collider.copy();mirror.data=collider.data
    bpy.context.collection.objects.link(mirror)
    mirror.location.x=2;mirror.scale.x=-1
    mirror["rg_id"]="floor_collision_b";mirror["rg_room"]="room_b"
    assert "FINISHED" in bpy.ops.retrogiva.export_glb(filepath=str(dest.with_name("collision-smoke.glb")))
finally:
    rg.unregister()
