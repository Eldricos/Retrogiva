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
    bpy.ops.object.empty_add(location=(0,0,1))
    spawn = bpy.context.object
    assert "FINISHED" in bpy.ops.retrogiva.tag(kind="player_spawn")
    spawn["rg_room"] = "room_a"
    assert "FINISHED" in bpy.ops.retrogiva.validate()
    dest = Path(sys.argv[sys.argv.index("--")+1]).resolve()
    assert "FINISHED" in bpy.ops.retrogiva.export_glb(filepath=str(dest))
    assert dest.is_file()
finally:
    rg.unregister()
