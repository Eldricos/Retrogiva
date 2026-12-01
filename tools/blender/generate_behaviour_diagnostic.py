# SPDX-License-Identifier: GPL-3.0-or-later
"""Original AI diagnostic: cover, open floor, two independent automata."""
import bpy,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_diagnostic import rg,tag,cube,mat
def generate(dest):
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    dest.parent.mkdir(parents=True,exist_ok=True)
    room="behaviour_room"
    cube(room,(0,0,2),(20,20,5),None,kind="room")
    floor=mat("BehaviourFloor",(.14,.19,.24),emission=True)
    wall=mat("BehaviourWall",(.55,.29,.13),emission=True)
    steel=mat("BehaviourSteel",(.32,.41,.48),emission=True)
    def solid(name,loc,dims,surface):
        cube(name,loc,dims,surface,room);cube(name+"_collision",loc,dims,None,room,kind="collision")
    solid("floor",(0,0,-.15),(18,18,.3),floor)
    solid("cover",(0,0,1.4),(2,2,2.8),wall)
    solid("north",(0,8.9,2),(18,.2,4),steel)
    solid("south",(0,-8.9,2),(18,.2,4),steel)
    solid("west",(-8.9,0,2),(.2,18,4),steel)
    solid("east",(8.9,0,2),(.2,18,4),steel)
    grid=[-8,-1.4,1.4,8]
    vertices=[];faces=[]
    for row in range(3):
        for col in range(3):
            if row==1 and col==1:continue
            x0,x1=grid[col:col+2];y0,y1=grid[row:row+2]
            i=len(vertices);vertices.extend([(x0,y0,0),(x1,y0,0),(x1,y1,0),(x0,y1,0)])
            faces.extend([(i,i+1,i+2),(i,i+2,i+3)])
    mesh=bpy.data.meshes.new("behaviour_navigation");mesh.from_pydata(vertices,[],faces);mesh.update()
    obj=bpy.data.objects.new("behaviour_navigation",mesh);bpy.context.collection.objects.link(obj);tag(obj,"navigation","behaviour_navigation",room)
    for name,x,y in [("ai_automaton_a",-3,3),("ai_automaton_b",3,3)]:
        bpy.ops.object.empty_add(location=(x,y,.002))
        tag(bpy.context.object,"enemy_spawn",name,room)["rg_resource"]="automaton"
    bpy.ops.object.empty_add(location=(0,-7,1.602));tag(bpy.context.object,"player_spawn","spawn",room)
    errors=rg.preflight(bpy.context)
    if errors:raise RuntimeError("; ".join(errors))
    if "FINISHED" not in bpy.ops.retrogiva.export_glb(filepath=str(dest)):raise RuntimeError("Behaviour export failed")
    bpy.ops.wm.save_as_mainfile(filepath=str(dest.with_suffix(".blend")))
if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve())
    finally:rg.unregister()
