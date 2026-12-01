# SPDX-License-Identifier: GPL-3.0-or-later
"""Authored navigation ring, ramp, elevated landing and separate island."""
import bpy,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_diagnostic import rg,tag,cube,mat
def generate(dest,routes=False):
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    dest.parent.mkdir(parents=True,exist_ok=True)
    room="navigation_room"
    cube(room,(1,1,2),(18,22,6),None,kind="room")
    floor=mat("NavFloor",(.14,.19,.24),emission=True)
    wall=mat("NavObstacle",(.62,.29,.12),emission=True)
    landing=mat("NavLanding",(.24,.41,.39),emission=True)
    def solid(name,loc,dims,surface):
        cube(name,loc,dims,surface,room)
        cube(name+"_collision",loc,dims,None,room,kind="collision")
    def surface(name,points,faces,kind,material=None):
        mesh=bpy.data.meshes.new(name);mesh.from_pydata(points,[],faces);mesh.update()
        o=bpy.data.objects.new(name,mesh);bpy.context.collection.objects.link(o)
        if material:mesh.materials.append(material)
        return tag(o,kind,name,room)
    solid("floor",(0,-.5,-.15),(12,11,.3),floor)
    solid("obstacle",(0,0,1.3),(1.4,1.4,2.6),wall)
    cube("landing",(0,8,.85),(2,2,.3),landing,room)
    solid("island",(7,1,1.35),(2,2,.3),landing)
    # 8 quads surrounding central exclusion, across two distinct authored nodes.
    grid=[-5,-1,1,5]
    for row in range(3):
        vertices=[];faces=[]
        for col in range(3):
            if row==1 and col==1:continue
            x0,x1=grid[col:col+2];y0,y1=grid[row:row+2]
            i=len(vertices);vertices.extend([(x0,y0,0),(x1,y0,0),(x1,y1,0),(x0,y1,0)])
            faces.extend([(i,i+1,i+2),(i,i+2,i+3)])
        surface("nav_row_"+str(row),vertices,faces,"navigation")
    ramp=[(-1,5,0),(1,5,0),(1,7,1),(-1,7,1)]
    tris=[(0,1,2),(0,2,3)]
    surface("ramp",ramp,tris,"render",landing)
    # Continuous open walkable collision surface, without a vertical front
    # face at the ramp crest. The visible landing remains a solid slab.
    # The two surfaces share the exact crest vertices.
    walkable=ramp+[ (1,9,1),(-1,9,1) ]
    surface("ramp_landing_collision",walkable,tris+[(3,2,4),(3,4,5)],"collision")
    surface("nav_ramp",ramp,tris,"navigation")
    surface("nav_landing",[(-1,7,1),(1,7,1),(1,9,1),(-1,9,1)],tris,"navigation")
    surface("nav_island",[(6,0,1.5),(8,0,1.5),(8,2,1.5),(6,2,1.5)],tris,"navigation")
    if routes:
        # Explicit diagnostic commands select destinations; no perception AI.
        bpy.ops.object.empty_add(location=(-3,-3,0.002))
        e=tag(bpy.context.object,"enemy_spawn","route_automaton",room);e["rg_resource"]="automaton"
        # A temporary physical gate across the right-hand corridor.
        cube("route_gate",(3,0,1.2),(4,.2,2.4),wall,room,kind="door")
    bpy.ops.object.empty_add(location=((-3.8,-3.8,1.602) if routes else (-3,-3,1.602)));tag(bpy.context.object,"player_spawn","spawn",room)
    errors=rg.preflight(bpy.context)
    if errors:raise RuntimeError("; ".join(errors))
    if "FINISHED" not in bpy.ops.retrogiva.export_glb(filepath=str(dest)):raise RuntimeError("Navigation export failed")
    bpy.ops.wm.save_as_mainfile(filepath=str(dest.with_suffix(".blend")))
if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve())
    finally:rg.unregister()
