# SPDX-License-Identifier: GPL-3.0-or-later
"""Reproducible original M4 diagnostic; run in Blender background mode."""
import bpy
import math
import struct
import zlib
import sys
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tools/blender"))
import retrogiva_exporter as rg

# Blender coordinates: X east, Y north, Z up. Eight-unit square rooms,
# touching at boundaries; floors and ceilings inside the volumes.
ROOMS = [
    ("engineering",-8,8),("upper_corridor",0,8),("control",8,8),
    ("boiler",-8,0),("hall",0,0),("security",8,0),
    ("storage",-8,-8),("lower_corridor",0,-8),("maintenance",8,-8)]
LINKS = [
    ("engineering","upper_corridor"),("upper_corridor","control"),
    ("upper_corridor","hall"),("boiler","hall"),("hall","security"),
    ("hall","lower_corridor"),("storage","lower_corridor"),("lower_corridor","maintenance"),
    ("engineering","boiler"),("control","security")]
POS={name:(x,y) for name,x,y in ROOMS}
COLORS=[(0.72,0.38,0.12),(0.46,0.58,0.72),(0.23,0.55,0.78),
        (0.82,0.31,0.09),(0.56,0.54,0.40),(0.74,0.22,0.16),
        (0.40,0.42,0.34),(0.47,0.48,0.50),(0.22,0.37,0.48)]

def tag(o,kind,ident,room=None):
    o.name=ident
    o["rg_version"],o["rg_kind"],o["rg_id"]=1,kind,ident
    o["rg_visible"]=int(kind in rg.schema.VISIBLE)
    if room:o["rg_room"]=room
    return o

def png(path,w,h,pixel):
    def chunk(kind,data):
        return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)
    raw=b"".join(b"\x00"+bytes(c for x in range(w) for c in pixel(x,y)) for y in range(h))
    path.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,8,2,0,0,0))+
                     chunk(b"IDAT",zlib.compress(raw))+chunk(b"IEND",b""))

def mat(name,color,atlas=None,emission=False,texture=None):
    m=bpy.data.materials.new(name);m.use_nodes=True
    n=next(n for n in m.node_tree.nodes if n.type=="BSDF_PRINCIPLED")
    n.inputs["Base Color"].default_value=(*color,1)
    n.inputs["Metallic"].default_value=0
    n.inputs["Roughness"].default_value=.8
    if emission:
        n.inputs["Emission Color"].default_value=(*color,1)
        n.inputs["Emission Strength"].default_value=.75
    if texture:
        t=m.node_tree.nodes.new("ShaderNodeTexImage");t.image=texture
        uv=m.node_tree.nodes.new("ShaderNodeUVMap");uv.uv_map="Diffuse"
        m.node_tree.links.new(uv.outputs["UV"],t.inputs["Vector"])
        m.node_tree.links.new(t.outputs["Color"],n.inputs["Base Color"])
    if atlas:
        m["rg_lightmap_png"]=str(atlas)
        # Force Blender to export the secondary UV layer through its standard
        # occlusion association; the Retrogiva postprocessor replaces it.
        image=bpy.data.images.get("AtlasUVAnchor")
        if image is None:
            image=bpy.data.images.new("AtlasUVAnchor",width=1,height=1,alpha=False)
            image.pixels[:]=[1,1,1,1];image.pack()
        lm=m.node_tree.nodes.new("ShaderNodeTexImage");lm.image=image
        uv=m.node_tree.nodes.new("ShaderNodeUVMap");uv.uv_map="Lightmap"
        m.node_tree.links.new(uv.outputs["UV"],lm.inputs["Vector"])
        group=bpy.data.node_groups.get("glTF Material Output")
        if group is None:
            group=bpy.data.node_groups.new("glTF Material Output","ShaderNodeTree")
            group.interface.new_socket(name="Occlusion",in_out="INPUT",socket_type="NodeSocketFloat")
        gn=m.node_tree.nodes.new("ShaderNodeGroup");gn.node_tree=group
        m.node_tree.links.new(lm.outputs["Color"],gn.inputs["Occlusion"])
    return m

def cube(name,loc,dims,material,room=None,kind="render",tile=None):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc)
    o=bpy.context.object
    o.dimensions=dims
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    if material:o.data.materials.append(material)
    if tile is not None:
        uv=o.data.uv_layers[0];uv.name="Diffuse"
        lm=o.data.uv_layers.new(name="Lightmap")
        # Six faces use disjoint padded sub-islands within a 32x32 tile.
        # Deliberate synthetic lighting, not a Cycles bake.
        tx,ty=tile%3,tile//3
        for face in o.data.polygons:
            fx,fy=face.index%3,face.index//3
            for k,loop in enumerate(face.loop_indices):
                u,v=((0,0),(1,0),(1,1),(0,1))[k]
                lm.data[loop].uv=((tx*32+fx*10+2+6*u)/96,
                                  (ty*32+fy*14+2+10*v)/96)
    # Preserve the UV islands and interpolate both UV sets while adding
    # vertices for local lighting. No new draw calls or room/portal nodes.
    if tile is not None and room in ("engineering","boiler","security"):
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.subdivide(number_cuts=7,smoothness=0)
        bpy.ops.object.mode_set(mode="OBJECT")
    return tag(o,kind,name,room)

def panel(name,loc,dims,material,room):
    return cube(name,loc,dims,material,room)

def portal(a,b):
    ax,ay=POS[a];bx,by=POS[b]
    bpy.ops.mesh.primitive_plane_add(size=1,location=((ax+bx)/2,(ay+by)/2,1.4))
    o=bpy.context.object
    if ax!=bx:o.rotation_euler=(0,math.pi/2,0);o.scale=(2.8,2,1)
    else:o.rotation_euler=(math.pi/2,0,0);o.scale=(2,2.8,1)
    tag(o,"portal","portal_"+a+"_"+b,a)["rg_room_to"]=b

def light(name,room,location,color,motion,radius=5,intensity=.8):
    bpy.ops.object.empty_add(location=location)
    o=tag(bpy.context.object,"point_light",name,room)
    for k,v in zip(("r","g","b"),color):o["rg_light_"+k]=float(v)
    o["rg_light_radius"]=float(radius)
    o["rg_light_intensity"]=float(intensity)
    o["rg_light_motion"]=motion
    o["rg_light_low"]=.15
    o["rg_light_hz"]=1.2

def generate(dest):
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    dest.parent.mkdir(parents=True,exist_ok=True)
    atlas=dest.with_name("diagnostic-atlas.png")
    # PNG rows are top-down; glTF UVs are flipped by Blender.
    def atlas_pixel(x,y):
        i=(2-y//32)*3+x//32
        c=COLORS[i]
        animated=ROOMS[i][0] in ("engineering","boiler","security")
        gain=(.19 if animated else .64)+(.10 if animated else .22)*((x%32+y%32)/62)
        return tuple(round(255*min(1,v*gain+(.025 if animated else .08))) for v in c)
    png(atlas,96,96,atlas_pixel)
    steel=bpy.data.images.new("SteelPanels",width=32,height=32,alpha=False)
    steel.pixels[:]=[v for y in range(32) for x in range(32) for v in
        ((.18,.20,.22,1) if x%16 in (0,1) or y%16 in (0,1) else
         (.55+.06*((x+y)%3),.57,.59,1))]
    steel.pack()
    wall=mat("RG_LM_Steel",(.65,.67,.70),atlas,texture=steel)
    floor=mat("RG_LM_Floor",(.48,.42,.33),atlas)
    brass=mat("Brass",(.62,.35,.12))
    iron=mat("Iron",(.22,.24,.26))
    brick=mat("Brick",(.38,.19,.12))
    glow=mat("Indicator",(.1,.75,.38),emission=True)
    warning=mat("Warning",(.9,.12,.03),emission=True)
    # Dark base with bright emission makes a lamp's on/off range unmistakable.
    for indicator in (glow,warning):
        n=next(n for n in indicator.node_tree.nodes if n.type=="BSDF_PRINCIPLED")
        n.inputs["Base Color"].default_value=(.025,.025,.025,1)
        n.inputs["Emission Strength"].default_value=1
    adjacency={name:set() for name in POS}
    for a,b in LINKS:adjacency[a].add(b);adjacency[b].add(a)
    crate=None
    for i,(name,x,y) in enumerate(ROOMS):
        cube(name,(x,y,2),(8,8,4),None,kind="room")
        cube(name+"_floor",(x,y,.06),(7.98,7.98,.12),floor,name,tile=i)
        cube(name+"_ceiling",(x,y,3.94),(7.98,7.98,.12),wall,name,tile=i)
        # Each room owns its wall halves. Portal openings are 2 x 2.8.
        for side,dx,dy in (("east",1,0),("west",-1,0),("north",0,1),("south",0,-1)):
            neighbor=next((n for n,(nx,ny) in POS.items() if (nx,ny)==(x+8*dx,y+8*dy)),None)
            opening=neighbor in adjacency[name]
            def segment(suffix,offset,width,z,height):
                loc=(x+dx*3.94+dy*offset,y+dy*3.94+dx*offset,z)
                dims=(.12,width,height) if dx else (width,.12,height)
                cube(name+"_"+side+suffix,loc,dims,wall,name,tile=i)
            if opening:
                segment("_left",-2.49,2.98,2,4);segment("_right",2.49,2.98,2,4)
                segment("_lintel",0,2,3.4,1.2)
            else:segment("",0,7.98,2,4)
        # Side machinery stays out of the central portal sightlines.
        for j in range(4):
            px=x-2.8+j*.75;py=y+2.8
            panel(f"{name}_pipe_{j}",(px,py,1.55),(.28,.28,2.8),brass,name)
            panel(f"{name}_collar_{j}",(px,py,1.8),(.46,.46,.25),iron,name)
        panel(name+"_bank",(x+2.5,y-2.5,.85),(1.4,1.1,1.5),brick if name=="boiler" else iron,name)
        panel(name+"_indicator",(x+2.5,y-1.94,1.15),(.95,.08,.34),warning if name=="security" else glow,name)
        for j in range(12 if name=="storage" else 3):
            loc=(x-2.8+(j%4)*.72,y-2.8+(j//4)*.72,.45)
            if crate is None:crate=panel(name+"_crate_0",loc,(.62,.62,.65),brass,name)
            else:
                o=crate.copy();o.data=crate.data;bpy.context.collection.objects.link(o)
                o.location=loc;tag(o,"render",f"{name}_crate_{j}",name)
        motion="pulse" if name=="security" else "flicker" if name in ("engineering","boiler") else "steady"
        if motion=="steady":
            light(name+"_light",name,(x,y,2.9),COLORS[i],motion)
        else:
            # Just above and in front of the indicator, within the room.
            rgb=(1,.25,.06) if name=="security" else (1,.58,.18)
            light(name+"_light",name,(x+2.2,y-2.9,2.0),rgb,motion,6.5,1)
            o=bpy.context.object
            o["rg_light_low"]=0.
            o["rg_light_hz"]=.8 if motion=="pulse" else 2.5
    for a,b in LINKS:portal(a,b)
    # One visible diagnostic shutter is controlled by viewer O for this portal.
    # Static mesh is hidden while open, shown while closed via authored ID.
    # It is outside ordinary render membership only when the viewer masks it.
    shutter=panel("shutter_security",(3.92,0,1.4),(.12,1.98,2.8),iron,"hall")
    shutter["rg_id"]="shutter_portal_hall_security"
    bpy.ops.object.empty_add(location=(0,-8,1.6))
    spawn=tag(bpy.context.object,"player_spawn","spawn","lower_corridor")
    # Empty nodes are basis-converted by Blender: local +Y becomes glTF -Z.
    # Identity in Blender therefore faces north (+Y), not the ceiling.
    spawn.rotation_euler=(0,0,0)
    light("global_fill",None,(0,0,2.8),(.3,.4,.5),"steady",8,.2)
    errors=rg.preflight(bpy.context)
    if errors:raise RuntimeError("; ".join(errors))
    result=bpy.ops.retrogiva.export_glb(filepath=str(dest))
    if "FINISHED" not in result:raise RuntimeError("Diagnostic export failed")
    print("DIAGNOSTIC EXPORT",len(ROOMS),"rooms",len(LINKS),"portals",dest.name)

if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve())
    finally:rg.unregister()
