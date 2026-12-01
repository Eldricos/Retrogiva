# SPDX-License-Identifier: GPL-3.0-or-later
"""Stationary mechanical targets; no enemy AI or attack behaviour."""
import bpy,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_diagnostic import rg,tag,cube,mat
def generate(dest,automata=False):
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    dest.parent.mkdir(parents=True,exist_ok=True)
    room="range_room"
    cube(room,(0,0,2.5),(18,20,5),None,kind="room")
    steel=mat("RangeSteel",(.28,.34,.39),emission=True)
    brass=mat("RangeBrass",(.73,.43,.14),emission=True)
    cyan=mat("TargetCyan",(.08,.75,.9),emission=True)
    floor=mat("RangeFloor",(.16,.20,.23),emission=True)
    ceiling=mat("RangeCeiling",(.42,.46,.49),emission=True)
    cover=mat("RangeCover",(.56,.27,.12),emission=True)
    def solid(name,loc,dims):
        surface=floor if name=="floor" else ceiling if name=="ceiling" else cover if name=="cover" else steel
        cube(name,loc,dims,surface,room)
        cube(name+"_collision",loc,dims,None,room,kind="collision")
    solid("floor",(0,0,-.15),(18,20,.3))
    solid("back",(0,9.9,2.5),(18,.2,5))
    solid("left",(-8.9,0,2.5),(.2,20,5))
    solid("right",(8.9,0,2.5),(.2,20,5))
    solid("rear",(0,-9.9,2.5),(18,.2,5))
    solid("ceiling",(0,0,4.95),(18,20,.1))
    solid("cover",(3,0,1.4),(2.6,.35,2.8))
    def target(name,x,y):
        if automata:
            bpy.ops.object.empty_add(location=(x,y,0))
            o=tag(bpy.context.object,"enemy_spawn",name,room)
            o["rg_resource"]="automaton";return
        o=cube(name,(x,y,0),(.9,.9,1.8),cyan,room,kind="enemy_spawn")
        # Shift mesh relative to feet origin; authored bounds match proxy.
        for vert in o.data.vertices:vert.co.z+=.9
        o["rg_resource"]="mechanical_target";o["rg_visible"]=1
    target("target_open",-3,3)
    target("target_near",0,2)
    target("target_far",0,6)
    target("target_cover",3,3)
    cube("gate",(6,0,1.2),(1.8,.25,2.4),brass,room,kind="door")
    target("target_gate",6,3)
    bpy.ops.object.empty_add(location=(0,-5,1.602));tag(bpy.context.object,"player_spawn","spawn",room)
    errors=rg.preflight(bpy.context)
    if errors:raise RuntimeError("; ".join(errors))
    if "FINISHED" not in bpy.ops.retrogiva.export_glb(filepath=str(dest)):raise RuntimeError("Combat export failed")
if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve())
    finally:rg.unregister()
