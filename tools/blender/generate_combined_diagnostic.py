# SPDX-License-Identifier: GPL-3.0-or-later
"""Original compact steampunk gameplay course. Blender Z up, metres."""
import bpy,sys,math
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_diagnostic import rg,tag,cube,mat,png,light
def generate(dest,combat=False,slice_mode=False):
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    dest.parent.mkdir(parents=True,exist_ok=True)
    atlas=dest.with_name("vertical-slice-atlas.png" if slice_mode else "integrated-atlas.png" if combat else "combined-atlas.png")
    # Authored synthetic baked-style RGB lightmap, independent of runtime lights.
    png(atlas,96,96,lambda x,y:(int(105+35*(x%32)/31),int(91+25*(y%32)/31),int(70+20*(x%32)/31)))
    steel=mat("RG_LM_CombinedSteel",(.6,.64,.68),atlas)
    floor=mat("RG_LM_CombinedFloor",(.5,.45,.37),atlas)
    brass=mat("CombinedBrass",(.68,.39,.13))
    iron=mat("CombinedIron",(.26,.29,.32))
    green=mat("CombinedGreen",(.1,.85,.3),emission=True)
    red=mat("CombinedRed",(.85,.08,.04),emission=True)
    blue=mat("CombinedBlue",(.12,.4,.8),emission=True)
    rooms=["entrance","engineering","storage","security","shaft","control"]
    if slice_mode:
        # Original procedural diffuse texture, packed into the GLB.
        tex=bpy.data.images.new("FoundryPanels",width=32,height=32,alpha=False)
        tex.pixels[:]=[v for y in range(32) for x in range(32) for v in
            ((.12,.15,.16,1) if x%16==0 or y%16==0 else
             (.30,.34,.35,1) if x%16==1 or y%16==1 else
             (.45+.025*((x*13+y*7)%5),.48,.49,1))]
        tex.pack()
        steel=mat("RG_LM_FoundryPanels",(.6,.64,.68),atlas,texture=tex)
        copper=mat("FoundryCopper",(.58,.24,.10))
        dark=mat("FoundryDarkIron",(.12,.16,.17))
        glow=mat("FoundryAmber",(.94,.48,.12),emission=True)
        ivory=mat("FoundryIvory",(.86,.75,.51),emission=True)
    def solid(name,loc,dims,material,room,tile=None):
        cube(name,loc,dims,material,room,tile=tile)
        cube(name+"_collision",loc,dims,None,room,kind="collision")
    for i,room in enumerate(rooms):
        y=i*8
        cube(room,(0,y,3),(8,8,6),None,kind="room")
        solid(room+"_floor",(0,y,-.1),(8,8,.2),floor,room,i)
        solid(room+"_ceiling",(0,y,5.95),(8,8,.1),steel,room,i)
        for side,x in (("west",-3.95),("east",3.95)):
            solid(room+"_"+side,(x,y,3),(.1,8,6),steel,room,i)
        if i==0:solid(room+"_south",(0,y-3.95,3),(8,.1,6),steel,room,i)
        if i==5:solid(room+"_north",(0,y+3.95,3),(8,.1,6),steel,room,i)
        # Full-height boundary wings; centre opening 2m wide. At shaft/control
        # boundary the elevated walkway is the only crossing.
        if i<5:
            for side,x in (("left",-2.5),("right",2.5)):
                solid(room+"_boundary_"+side,(x,y+3.95,3),(3,.1,6),steel,room,i)
            if i==4:
                solid("shaft_lower_barrier",(0,y+3.95,1.075),(2,.1,2.15),steel,room,i)
            bpy.ops.mesh.primitive_plane_add(size=1,location=(0,y+4,3))
            o=bpy.context.object;o.rotation_euler=(math.pi/2,0,0);o.scale=(2,6,1)
            tag(o,"portal","portal_"+room,room)["rg_room_to"]=rooms[i+1]
        for j in range(3):
            cube(room+"_pipe_"+str(j),(-3.4+j*.38,y+2.7,2.5),(.23,.24,4.7),brass,room)
            cube(room+"_collar_"+str(j),(-3.4+j*.38,y+2.7,2.2),(.35,.36,.2),iron,room)
        solid(room+"_machine",(2.65,y+.5,.8),(1.4,1.6,1.6),iron,room)
        cube(room+"_lamp",(2.65,y-.32,1.3),(.8,.06,.24),green,room)
        light(room+"_light",room,(0,y,3.7),(1,.65,.3) if i%2==0 else (.35,.65,1),"steady" if slice_mode else "pulse" if i==1 else "steady",6,.8)
        if slice_mode:
            # Wall-mounted details stay outside the established capsule route.
            for side in (-1,1):
                x=side*3.78
                for yy in (-2.9,0,2.9):
                    cube(f"{room}_rib_{side}_{yy}",(x,y+yy,3),(.22,.20,5.7),dark,room)
                for z in (2.7,3.15):
                    cube(f"{room}_conduit_{side}_{z}",(side*3.62,y,z),(.16,7.5,.16),copper,room)
                cube(f"{room}_lamp_housing_{side}",(side*3.56,y-1.8,3.7),(.35,.7,.55),dark,room)
                cube(f"{room}_lamp_glass_{side}",(side*3.35,y-1.8,3.7),(.08,.48,.32),glow,room)
            # Ceiling beams above the maximum traversable player height.
            for yy in (-2.5,2.5):
                cube(f"{room}_beam_{yy}",(0,y+yy,5.63),(7.7,.22,.36),dark,room)
            # Distinct silhouette on the existing machine footprint, no added
            # collision obstacles in navigation or walkway.
            cube(room+"_machine_cap",(2.65,y+.5,1.69),(1.36,1.55,.18),brass,room)
            cube(room+"_machine_crown",(2.65,y+.5,1.91),(.9,.9,.28),copper,room)
            for j in range(4):
                cube(f"{room}_vent_{j}",(2.2+j*.28,y-.32,.7),(.15,.05,.54),dark,room)
            # Sector identifier with simple mesh glyphs made from cube bars;
            # a separate texture sign is supplied in a later art pass.
            for j in range(i+1):
                cube(f"{room}_sector_mark_{j}",(-2.9+j*.22,y-3.82,2.9),(.12,.06,.40),ivory,room)
    def gate(name,y,room,z=1.2,key=None):
        o=cube(name,(0,y,z),(2,.18,2.4),brass,room,kind="door")
        if key:o["rg_key"]=key
        # Block jumping/falling around the door using full-height side walls;
        # door travel itself is unobstructed.
        return o
    gate("entry_gate",3.9,"entrance")
    gate("plate_gate",11.9,"engineering")
    gate("security_gate",27.9,"security",key="red")
    reader=cube("reader",(-1.25,27.65,1.2),(.3,.2,.4),blue,"security",kind="keycard_reader")
    reader["rg_target"]="security_gate";reader["rg_key"]="red"
    card=cube("red_card",(-2,16,.65),(.35,.25,.12),red,"storage",kind="pickup");card["rg_resource"]="red"
    def trigger(name,loc,dims,room,target,mode="enter",action="open"):
        o=cube(name,loc,dims,None,room,kind="trigger")
        o["rg_target"]=target;o["rg_trigger_mode"]=mode;o["rg_trigger_action"]=action
    cube("plate_marker",(0,11.1,.012),(1.8,3.8,.02),green,"engineering")
    trigger("plate",(0,11.9,.7),(2,4,1.6),"engineering","plate_gate","hold")
    cube("lift",(0,32,.075),(2,2,.15),blue,"shaft",kind="elevator")
    solid("upper_walkway",(0,34.45,2.025),(2,2.9,.25),steel,"shaft",4)
    solid("control_walkway",(0,40,2.025),(2,8,.25),steel,"control",5)
    gate("exit_gate",41.8,"control",3.35)
    # Exit gate is across the raised walkway; wings prevent walking around it
    # at upper elevation without falling to lower floor.
    solid("control_gate_left",(-2.5,41.8,3.1),(3,.18,1.9),steel,"control",5)
    solid("control_gate_right",(2.5,41.8,3.1),(3,.18,1.9),steel,"control",5)
    cube("final_plate_marker",(0,39.8,2.162),(1.8,1.2,.02),green,"control")
    trigger("final_plate",(0,39.8,2.85),(2,1.2,1.6),"control","exit_gate","once")
    cube("finish_marker",(0,43,2.162),(1.8,1.3,.02),blue,"control")
    cube("finish_zone",(0,43,2.85),(2,1.3,1.6),None,"control",kind="trigger")
    if combat:
        # Independent room-local navigation surfaces. No links through doors
        # or onto the moving elevator; physical gate occlusion still applies.
        for room,y,x in [("engineering",8,-1.8),("storage",16,-1.8)]:
            name=("ai_automaton_refined_" if slice_mode else "ai_automaton_")+room
            bpy.ops.object.empty_add(location=(x,y+.8,.002))
            tag(bpy.context.object,"enemy_spawn",name,room)["rg_resource"]="automaton"
            # rectangle excludes right-side machinery; use exact metre coordinates
            verts=[(-3.3,y-3.4,0),(1.55,y-3.4,0),(1.55,y+3.4,0),(-3.3,y+3.4,0)]
            mesh=bpy.data.meshes.new("nav_"+room);mesh.from_pydata(verts,[],[(0,1,2),(0,2,3)]);mesh.update()
            obj=bpy.data.objects.new("nav_"+room,mesh);bpy.context.collection.objects.link(obj);tag(obj,"navigation","nav_"+room,room)
    if slice_mode:
        # Ambient sources share the existing gameplay audio and particle systems.
        for name,pos,room,kind,preset in [
            ("foundry_steam",(-2.9,6,.4),"engineering","particle_emitter","steam"),
            ("foundry_motes",(2.5,18,1.6),"storage","particle_emitter","motes"),
            ("shaft_steam",(-2.8,32,.4),"shaft","particle_emitter","steam"),
            ("foundry_hiss",(-2.9,6,.4),"engineering","audio_emitter","steam"),
            ("foundry_machine",(2.65,8.5,1),"engineering","audio_emitter","machine"),
            ("shaft_machine",(2.65,32.5,1),"shaft","audio_emitter","machine")]:
            bpy.ops.object.empty_add(location=pos)
            tag(bpy.context.object,kind,name,room)["rg_resource"]=preset
    bpy.ops.object.empty_add(location=(0,-2,1.602));tag(bpy.context.object,"player_spawn","spawn","entrance")
    errors=rg.preflight(bpy.context)
    if errors:raise RuntimeError("; ".join(errors))
    if "FINISHED" not in bpy.ops.retrogiva.export_glb(filepath=str(dest)):raise RuntimeError("Combined export failed")
    bpy.ops.wm.save_as_mainfile(filepath=str(dest.with_suffix(".blend")))
if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve())
    finally:rg.unregister()
