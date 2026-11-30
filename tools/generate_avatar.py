# SPDX-License-Identifier: GPL-3.0-or-later
"""Deterministic original low-poly diagnostic character, glTF metres/Y-up/-Z forward.
No third-party assets. Direct GLB authoring isolates runtime from Blender exporter changes.
"""
import json
import math
import struct
import sys
from pathlib import Path

def generate(path):
    data=bytearray()
    views=[]
    accessors=[]
    def accessor(values, typ, component=5126, **extra):
        width={"SCALAR":1,"VEC3":3,"VEC4":4,"MAT4":16}[typ]
        while len(data)%4:data.append(0)
        offset=len(data)
        code={5126:"f",5121:"B",5123:"H"}[component]
        data.extend(struct.pack("<"+code*len(values),*values))
        views.append(dict(buffer=0,byteOffset=offset,byteLength=len(data)-offset))
        accessors.append(dict(bufferView=len(views)-1,componentType=component,count=len(values)//width,type=typ,**extra))
        return len(accessors)-1
    # Absolute bind pivots; parent relationships include torso, head, limbs.
    bones=[("Root",-1,(0,.91,0)),("Torso",0,(0,1.02,0)),("Head",1,(0,1.49,0)),
           ("ArmL",1,(-.24,1.39,0)),("ArmR",1,(.24,1.39,0)),
           ("LegL",0,(-.12,.9,0)),("LegR",0,(.12,.9,0)),
           ("ShinL",5,(-.12,.47,0)),("ShinR",6,(.12,.47,0))]
    nodes=[dict(name="Avatar",mesh=0,skin=0)]
    for name,parent,p in bones:
        q=bones[parent][2] if parent>=0 else (0,0,0)
        nodes.append(dict(name=name,translation=[p[i]-q[i] for i in range(3)]))
    for i,(_,parent,_) in enumerate(bones):
        if parent>=0:nodes[parent+1].setdefault("children",[]).append(i+1)
    positions=[];normals=[];colors=[];joints=[];weights=[];indices=[]
    def box(center,size,bone,color):
        x,y,z=center;a,b,c=[v/2 for v in size]
        corners=[(x+sx*a,y+sy*b,z+sz*c) for sx,sy,sz in
                 [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]]
        for face,n in [((0,3,2,1),(0,0,-1)),((4,5,6,7),(0,0,1)),((0,4,7,3),(-1,0,0)),
                       ((1,2,6,5),(1,0,0)),((0,1,5,4),(0,-1,0)),((3,7,6,2),(0,1,0))]:
            base=len(positions)//3
            for i in face:
                positions.extend(corners[i]);normals.extend(n);colors.extend((*color,255))
                joints.extend((bone,0,0,0));weights.extend((255,0,0,0))
            indices.extend((base,base+1,base+2,base,base+2,base+3))
    coat=(75,116,130);brass=(190,135,55);dark=(48,55,65);skin=(202,157,115)
    box((0,1.22,0),(.42,.46,.25),1,coat)
    box((0,.96,0),(.39,.18,.24),0,dark)
    box((0,1.62,0),(.28,.30,.25),2,skin)
    box((0,1.77,0),(.34,.09,.29),2,brass)
    box((0,1.65,-.135),(.23,.08,.035),2,dark)
    box((0,1.24,.155),(.29,.29,.13),1,brass)
    for side,arm,leg,shin in [(-1,3,5,7),(1,4,6,8)]:
        box((side*.255,1.19,0),(.13,.39,.15),arm,coat)
        box((side*.255,.96,0),(.13,.12,.14),arm,brass)
        box((side*.12,.69,0),(.17,.40,.20),leg,dark)
        box((side*.12,.26,0),(.15,.40,.17),shin,coat)
        box((side*.12,.07,-.05),(.18,.14,.29),shin,dark)
    attrs={"POSITION":accessor(positions,"VEC3",min=[min(positions[i::3]) for i in range(3)],max=[max(positions[i::3]) for i in range(3)]),
           "NORMAL":accessor(normals,"VEC3"),"COLOR_0":accessor(colors,"VEC4",5121,normalized=True),
           "JOINTS_0":accessor(joints,"VEC4",5121),"WEIGHTS_0":accessor(weights,"VEC4",5121,normalized=True)}
    ix=accessor(indices,"SCALAR",5123)
    ib=[]
    for _,_,p in bones:ib.extend((1,0,0,0,0,1,0,0,0,0,1,0,-p[0],-p[1],-p[2],1))
    ibm=accessor(ib,"MAT4")
    animations=[]
    def anim(name,times,tracks):
        clock=accessor(times,"SCALAR",min=[times[0]],max=[times[-1]])
        samplers=[];channels=[]
        for bone,axis,angles in tracks:
            values=[]
            for angle in angles:
                h=math.radians(angle)/2;q=[0.,0.,0.,math.cos(h)];q[axis]=math.sin(h);values.extend(q)
            samplers.append(dict(input=clock,output=accessor(values,"VEC4"),interpolation="LINEAR"))
            channels.append(dict(sampler=len(samplers)-1,target=dict(node=bone+1,path="rotation")))
        animations.append(dict(name=name,samplers=samplers,channels=channels))
    anim("Idle",[0,1,2],[(1,2,[-2,2,-2]),(3,0,[3,-3,3]),(4,0,[-3,3,-3])])
    anim("Walk",[0,.25,.5,.75,1],[(3,0,[-35,0,35,0,-35]),(4,0,[35,0,-35,0,35]),
         (5,0,[40,0,-40,0,40]),(6,0,[-40,0,40,0,-40]),(7,0,[0,38,0,12,0]),(8,0,[0,12,0,38,0])])
    anim("Air",[0,.25],[(3,0,[-10,-25]),(4,0,[-10,-25]),(5,0,[15,25]),(6,0,[15,25]),(7,0,[-20,-35]),(8,0,[-20,-35])])
    doc=dict(asset=dict(version="2.0",generator="Retrogiva original diagnostic"),scene=0,scenes=[dict(nodes=[0,1])],nodes=nodes,
             meshes=[dict(name="Diagnostic explorer",primitives=[dict(attributes=attrs,indices=ix)])],
             skins=[dict(name="Explorer rig",joints=list(range(1,len(bones)+1)),skeleton=1,inverseBindMatrices=ibm)],
             animations=animations,bufferViews=views,accessors=accessors,buffers=[dict(byteLength=len(data))])
    encoded=json.dumps(doc,separators=(",",":")).encode()
    encoded+=b" "*(-len(encoded)%4);data.extend(b"\0"*(-len(data)%4))
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(struct.pack("<4sII",b"glTF",2,28+len(encoded)+len(data))+struct.pack("<I4s",len(encoded),b"JSON")+encoded+struct.pack("<I4s",len(data),b"BIN\0")+data)
if __name__=="__main__":generate(Path(sys.argv[1]))
