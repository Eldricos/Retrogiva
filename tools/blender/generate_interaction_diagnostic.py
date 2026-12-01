# SPDX-License-Identifier: GPL-3.0-or-later
"""M7 interaction course with doors, lift and reusable keycard access."""
import bpy
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_diagnostic import rg,tag,cube,mat
def generate(dest):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    dest.parent.mkdir(parents=True,exist_ok=True)
    room="interaction_room"
    cube(room,(0,0,2),(14,16,6),None,kind="room")
    floor=mat("Floor",(.25,.32,.38),emission=True)
    gold=mat("Door",(.65,.36,.1),emission=True)
    blue=mat("Reader",(.1,.55,.8),emission=True)
    red=mat("Card",(.8,.12,.08),emission=True)
    def solid(name,loc,dims,material):
        cube(name,loc,dims,material,room)
        cube(name+"_collision",loc,dims,None,room,kind="collision")
    solid("floor",(0,0,-.15),(12,14,.3),floor)
    solid("screen",(3,0,1.5),(3,.2,3),gold)
    door=cube("security_door",(0,2,1.2),(1.5,.25,2.4),gold,room,kind="door")
    door["rg_key"]="red"
    solid("security_wall_left",(-1.75,2,1.5),(2,.25,3),gold)
    solid("security_wall_right",(1.25,2,1.5),(1,.25,3),gold)
    reader=cube("security_reader",(-1.3,1.8,1.2),(.3,.2,.4),blue,room,kind="keycard_reader")
    reader["rg_target"]="security_door";reader["rg_key"]="red"
    card=cube("red_card",(2,2,.6),(.3,.2,.12),red,room,kind="pickup");card["rg_resource"]="red"
    # Low step-on platform; upper landing flush at the high stop.
    cube("lift",(-3,2,.075),(1.8,1.8,.15),blue,room,kind="elevator")
    solid("lift_upper_landing",(-3,4.1,2.025),(2.6,2.4,.25),blue)
    # Separate low overhead clearance test on the eastern edge of the lift.
    # Passenger can stand on the west side for full travel.
    solid("lift_clearance_bar",(-2.12,2,3.25),(.26,1.8,.2),gold)
    # Unlocked door in a barrier on west side. Open travel is upward.
    cube("service_door",(-3,-1,1.2),(1.6,.25,2.4),gold,room,kind="door")
    solid("service_wall_left",(-5,-1,1.5),(2.4,.25,3),gold)
    solid("service_wall_right",(-1.5,-1,1.5),(1.4,.25,3),gold)
    green=mat("TriggerGreen",(.12,.75,.25),emission=True)
    purple=mat("TriggerPurple",(.65,.2,.8),emission=True)
    cube("automatic_door",(3,-3,1.2),(1.6,.25,2.4),gold,room,kind="door")
    solid("auto_wall_left",(1.6,-3,1.5),(1.2,.25,3),gold)
    solid("auto_wall_right",(4.8,-3,1.5),(2,.25,3),gold)
    cube("pressure_plate_visual",(3,-3,.009),(1.6,3,.016),green,room)
    plate=cube("pressure_plate",(3,-3,.75),(1.6,3,1.6),None,room,kind="trigger")
    plate["rg_target"]="automatic_door";plate["rg_trigger_mode"]="hold";plate["rg_trigger_action"]="open"
    # One-shot remote lift call well away from the original lift approach.
    cube("lift_call_visual",(-4,-5,.009),(1.2,1.2,.016),purple,room)
    call=cube("lift_call",(-4,-5,.75),(1.2,1.2,1.6),None,room,kind="trigger")
    call["rg_target"]="lift";call["rg_trigger_mode"]="once";call["rg_trigger_action"]="open"
    # A trigger targeting a locked door must not grant access.
    cube("security_test_visual",(0,-.5,.009),(1.2,1.2,.016),red,room)
    guard=cube("security_test",(0,-.5,.75),(1.2,1.2,1.6),None,room,kind="trigger")
    guard["rg_target"]="security_door";guard["rg_trigger_mode"]="enter";guard["rg_trigger_action"]="open"
    bpy.ops.object.empty_add(location=(0,-3,1.602));tag(bpy.context.object,"player_spawn","spawn",room)
    errors=rg.preflight(bpy.context)
    if errors:raise RuntimeError("; ".join(errors))
    if "FINISHED" not in bpy.ops.retrogiva.export_glb(filepath=str(dest)):raise RuntimeError("Interaction export failed")
if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve())
    finally:rg.unregister()
