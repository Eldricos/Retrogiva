# SPDX-License-Identifier: GPL-3.0-or-later
"""Two rooms, one door-controlled navigation bridge."""
import bpy,sys,math
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_diagnostic import rg,tag,cube,mat
def generate(dest,refined=False,effects=False,audio=False,game_audio=False):
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    dest.parent.mkdir(parents=True,exist_ok=True)
    floor=mat("CrossFloor",(.18,.25,.28),emission=True)
    wall=mat("CrossWall",(.42,.30,.17),emission=True)
    gate=mat("CrossGate",(.7,.4,.14),emission=True)
    def solid(name,loc,dims,material,room):
        cube(name,loc,dims,material,room)
        cube(name+"_collision",loc,dims,None,room,kind="collision")
    for room,y in [("cross_a",-4),("cross_b",4)]:
        cube(room,(0,y,3),(8,8,6),None,kind="room")
        solid(room+"_floor",(0,y,-.1),(8,8,.2),floor,room)
        solid(room+"_west",(-3.95,y,3),(.1,8,6),wall,room)
        solid(room+"_east",(3.95,y,3),(.1,8,6),wall,room)
        solid(room+"_ceiling",(0,y,5.95),(8,8,.1),wall,room)
        solid(room+"_end",(0,y*1.9875,3),(8,.1,6),wall,room)
    for side,x in [("left",-2.5),("right",2.5)]:
        solid("partition_"+side,(x,-.05,3),(3,.1,6),wall,"cross_a")
    bpy.ops.mesh.primitive_plane_add(size=1,location=(0,0,3))
    o=bpy.context.object;o.rotation_euler=(math.pi/2,0,0);o.scale=(2,6,1)
    tag(o,"portal","cross_portal","cross_a")["rg_room_to"]="cross_b"
    cube("cross_gate",(0,-.05,1.2),(2,.18,2.4),gate,"cross_a",kind="door")
    def nav(name,y0,y1,room):
        verts=[(-.65,y0,0),(.65,y0,0),(.65,y1,0),(-.65,y1,0)]
        mesh=bpy.data.meshes.new(name);mesh.from_pydata(verts,[],[(0,1,2),(0,2,3)]);mesh.update()
        o=bpy.data.objects.new(name,mesh);bpy.context.collection.objects.link(o);tag(o,"navigation",name,room)
    nav("nav_cross_a",-7,-.6,"cross_a")
    nav("nav_gate_cross_gate",-.6,.6,"cross_a")
    nav("nav_cross_b",.6,7,"cross_b")
    bpy.ops.object.empty_add(location=(0,3,.002))
    tag(bpy.context.object,"enemy_spawn",("ai_automaton_refined_cross" if refined else "ai_automaton_cross"),"cross_b")["rg_resource"]="automaton"
    bpy.ops.object.empty_add(location=(0,-2,1.602));tag(bpy.context.object,"player_spawn","spawn","cross_a")
    if effects:
        for name,pos,room,preset in [
            ("steam_vent",(-1.8,-1.4,.35),"cross_a","steam"),
            ("ambient_motes",(1.8,2,1.0),"cross_b","motes")]:
            bpy.ops.object.empty_add(location=pos)
            tag(bpy.context.object,"particle_emitter",name,room)["rg_resource"]=preset
    if audio:
        for name,pos,room,preset in [
            ("tone_left",(-2,-.9,1.4),"cross_a","tone_low"),
            ("tone_right",(2,-.9,1.4),"cross_a","tone_high")]:
            bpy.ops.object.empty_add(location=pos)
            tag(bpy.context.object,"audio_emitter",name,room)["rg_resource"]=preset
            cube(name+"_marker",pos,(.25,.25,.25),gate,room)
    if game_audio:
        for name,pos,room,preset in [
            ("steam_sound",(-1.8,-1.4,.35),"cross_a","steam"),
            ("machine_sound",(1.8,2,1.0),"cross_b","machine")]:
            bpy.ops.object.empty_add(location=pos)
            tag(bpy.context.object,"audio_emitter",name,room)["rg_resource"]=preset
        cube("audio_lift",(2.6,-4,.075),(1.4,1.4,.15),gate,"cross_a",kind="elevator")
        card=cube("audio_card",(-2,-3,.65),(.35,.25,.12),gate,"cross_a",kind="pickup")
        card["rg_resource"]="red"
        # Side-room locked gate for access feedback, outside the navigation strip.
        lock=cube("audio_lock",(2.5,5,1.2),(1.2,.18,2.4),gate,"cross_b",kind="door")
        lock["rg_key"]="red"
        reader=cube("audio_reader",(1.65,4.7,1.2),(.25,.2,.35),gate,"cross_b",kind="keycard_reader")
        reader["rg_target"]="audio_lock";reader["rg_key"]="red"
    errors=rg.preflight(bpy.context)
    if errors:raise RuntimeError("; ".join(errors))
    if "FINISHED" not in bpy.ops.retrogiva.export_glb(filepath=str(dest)):raise RuntimeError("Cross-room export failed")
    bpy.ops.wm.save_as_mainfile(filepath=str(dest.with_suffix(".blend")))
if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve())
    finally:rg.unregister()
