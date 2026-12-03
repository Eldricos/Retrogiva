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
        # Original 5x7 glyphs, no external fonts or generated mesh text.
        glyphs={
            "A":["01110","10001","10001","11111","10001","10001","10001"],
            "C":["01111","10000","10000","10000","10000","10000","01111"],
            "E":["11111","10000","10000","11110","10000","10000","11111"],
            "F":["11111","10000","10000","11110","10000","10000","10000"],
            "G":["01111","10000","10000","10111","10001","10001","01111"],
            "H":["10001","10001","10001","11111","10001","10001","10001"],
            "I":["11111","00100","00100","00100","00100","00100","11111"],
            "L":["10000","10000","10000","10000","10000","10000","11111"],
            "N":["10001","11001","10101","10011","10001","10001","10001"],
            "O":["01110","10001","10001","10001","10001","10001","01110"],
            "R":["11110","10001","10001","11110","10100","10010","10001"],
            "S":["01111","10000","10000","01110","00001","00001","11110"],
            "T":["11111","00100","00100","00100","00100","00100","00100"],
            "U":["10001","10001","10001","10001","10001","10001","01110"],
            "Y":["10001","10001","01010","00100","00100","00100","00100"],
            "D":["11110","10001","10001","10001","10001","10001","11110"],
            "M":["10001","11011","10101","10101","10001","10001","10001"],
            "P":["11110","10001","10001","11110","10000","10000","10000"],
            "V":["10001","10001","10001","10001","10001","01010","00100"],
            "X":["10001","10001","01010","00100","01010","10001","10001"],
            " ":["00000"]*7}
        def sign(name,label,x,y,z,room,width=2.4):
            w,h=128,32
            image=bpy.data.images.new(name,width=w,height=h,alpha=False)
            pixels=[.055,.075,.08,1]*(w*h)
            def pixel(px,py,color):
                k=4*(py*w+px);pixels[k:k+4]=color
            for py in range(h):
                for px in range(w):
                    if px in (1,w-2) or py in (1,h-2):pixel(px,py,[.65,.39,.13,1])
            offset=(w-(len(label)*12-2))//2
            for i,ch in enumerate(label):
                for row,bits in enumerate(glyphs[ch]):
                    for col,b in enumerate(bits):
                        if b=="1":
                            for dy in range(2):
                                for dx in range(2):pixel(offset+i*12+col*2+dx,9+(6-row)*2+dy,[.92,.82,.57,1])
            image.pixels[:]=pixels;image.pack()
            material=mat(name+"_material",(1,1,1),texture=image)
            # Plane faces the arriving player (south); explicit UVs.
            height=width/4
            mesh=bpy.data.meshes.new(name)
            mesh.from_pydata([(x-width/2,y,z-height/2),(x+width/2,y,z-height/2),
                             (x+width/2,y,z+height/2),(x-width/2,y,z+height/2)],[],[(0,1,2,3)])
            mesh.update();uv=mesh.uv_layers.new(name="Diffuse")
            for i,p in enumerate(((0,0),(1,0),(1,1),(0,1))):uv.data[i].uv=p
            obj=bpy.data.objects.new(name,mesh);bpy.context.collection.objects.link(obj)
            obj.data.materials.append(material);tag(obj,"render",name,room)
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
            # Signs face the approach, attached to the north boundary wings.
            label=["ENTRY","ENGINE","STORAGE","SECURITY","LIFT","CONTROL"][i]
            sign(room+"_sign",label,-2.5,y+3.87,3.65,room)
            # Distinct machinery silhouettes occupy existing wall/machine footprint.
            if room=="entrance":
                for j in range(3):
                    cube(f"entry_gauge_{j}",(2.23+j*.4,y-.34,1.06),(.26,.06,.26),ivory,room)
            elif room=="engineering":
                for j in range(3):
                    cube(f"boiler_band_{j}",(2.65,y+.5,1.98+j*.22),(.95,.95,.08),dark,room)
                cube("boiler_stack",(2.65,y+.5,2.65),(.48,.48,1.4),copper,room)
            elif room=="storage":
                for j in range(3):
                    cube(f"storage_crate_face_{j}",(2.2+j*.43,y-.34,.85),(.36,.06,1.3),brass,room)
                sign("storage_card_sign","ACCESS",-2.5,y+3.85,2.8,room)
            elif room=="security":
                for j in range(5):
                    cube(f"security_status_{j}",(2.13+j*.26,y-.34,1.06),(.16,.06,.16),red if j==0 else green,room)
            elif room=="shaft":
                for side in (-1,1):
                    cube(f"lift_guide_{side}",(side*1.14,y,3.1),(.12,.18,5.4),brass,room)
            elif room=="control":
                for j in range(4):
                    cube(f"control_display_{j}",(2.15+j*.32,y-.34,1.1),(.24,.05,.42),blue,room)
                sign("control_exit_sign","EXIT",0,y+3.85,4.4,room,1.6)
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
            ("shaft_machine_sound",(2.65,32.5,1),"shaft","audio_emitter","machine")]:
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
