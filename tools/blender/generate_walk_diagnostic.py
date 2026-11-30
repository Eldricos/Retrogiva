# SPDX-License-Identifier: GPL-3.0-or-later
"""Original M5 walk course; Blender background mode, metres, Z up."""
import sys
from pathlib import Path
import bpy
sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate_diagnostic import rg, tag, cube, mat

def generate(dest):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    dest.parent.mkdir(parents=True, exist_ok=True)
    gray=mat("CourseFloor",(.35,.42,.48),emission=True)
    blue=mat("Walkable",(.12,.55,.75),emission=True)
    red=mat("Blocked",(.8,.18,.08),emission=True)
    gold=mat("CameraTest",(.8,.55,.12),emission=True)
    room="course"
    cube(room,(0,3,2),(34,30,12),None,kind="room")
    def solid(name,loc,dims,material):
        cube(name,loc,dims,material,room)
        cube(name+"_collision",loc,dims,None,room,kind="collision")
    def ramp(name,x,y,rise,length,material):
        # Closed wedge; the two triangular ends are nondegenerate.
        verts=[(x-1.5,y,0),(x+1.5,y,0),(x+1.5,y+length,0),
               (x-1.5,y+length,0),(x-1.5,y+length,rise),(x+1.5,y+length,rise)]
        faces=[(0,3,2,1),(0,1,5,4),(0,4,3),(1,2,5),(3,4,5,2)]
        for kind,suffix in (("render",""),("collision","_collision")):
            mesh=bpy.data.meshes.new(name+suffix)
            mesh.from_pydata(verts,[],faces);mesh.update()
            obj=bpy.data.objects.new(name+suffix,mesh)
            bpy.context.collection.objects.link(obj)
            if kind=="render":mesh.materials.append(material)
            tag(obj,kind,name+suffix,room)
    solid("main_floor",(0,0,-.15),(28,18,.3),gray)
    solid("lower_landing",(0,11,-1.15),(28,4,.3),gray)
    solid("back_wall",(0,-8.8,1.5),(28,.2,3),gold)
    solid("slide_wall",(-11,1,1.5),(.2,6,3),gold)
    solid("corner_wall",(-9,4,1.5),(4,.2,3),gold)
    for x in (-7.5,-6.5):
        solid("corridor_"+str(x),(x,1,1.5),(.2,5,3),gold)
    # Three successive 18 cm treads; no overlapping top surfaces.
    for i in range(3):
        h=.18*(i+1)
        solid("step_"+str(i),(-3,1+i,h/2),(2.5,1,h),blue)
    solid("tall_step",(1,2,.2),(2.5,2,.4),red)
    ramp("gentle_ramp",5,0,1.5,4,blue)
    ramp("steep_ramp",10,0,3,1.5,red)
    solid("low_ceiling",(0,-3,1.95),(3,2,.2),red)
    solid("camera_pillar",(4,-4,1.5),(.8,.8,3),gold)
    bpy.ops.object.empty_add(location=(0,-7,1.602))
    tag(bpy.context.object,"player_spawn","spawn",room)
    errors=rg.preflight(bpy.context)
    if errors:raise RuntimeError("; ".join(errors))
    if "FINISHED" not in bpy.ops.retrogiva.export_glb(filepath=str(dest)):
        raise RuntimeError("Walk course export failed")
    bpy.ops.wm.save_as_mainfile(filepath=str(dest.with_suffix(".blend")))

if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve())
    finally:rg.unregister()
