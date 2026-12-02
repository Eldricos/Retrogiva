# SPDX-License-Identifier: GPL-3.0-or-later
"""Original Blender-authored articulated diagnostic. Z up, faces +Y (glTF -Z)."""
import bpy
import math
import sys
import json
import struct
from pathlib import Path
from mathutils import Quaternion

def generate(dest,automaton=False,attack=False):
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    scene=bpy.context.scene
    scene.render.fps=24
    scene.render.fps_base=1
    scene.frame_start=1
    scene.frame_end=49
    arm=bpy.data.armatures.new("ExplorerSkeleton")
    rig=bpy.data.objects.new("ExplorerRig",arm)
    scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    # All rest bones point +Z so local X rotations have predictable swing.
    specs=[("Root",None,(0,0,.88)),("Chest","Root",(0,0,1.02)),
           ("Head","Chest",(0,0,1.49))]
    for suffix,x in [('L',-.12),('R',.12)]:
        specs += [('Thigh'+suffix,'Root',(x,0,.88)),
                  ('Shin'+suffix,'Thigh'+suffix,(x,0,.47)),
                  ('Foot'+suffix,'Shin'+suffix,(x,0,.10)),
                  ('UpperArm'+suffix,'Chest',(x*2.15,0,1.39)),
                  ('Forearm'+suffix,'UpperArm'+suffix,(x*2.15,0,1.14))]
    for name,parent,head in specs:
        b=arm.edit_bones.new(name)
        b.head=head;b.tail=(head[0],head[1],head[2]+.12)
        if parent:b.parent=arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    vertices=[];faces=[];weights=[];slots=[]
    materials=[]
    palette=[('Enamel',(.24,.40,.46)),('Bronze',(.73,.39,.09)),('Iron',(.10,.13,.16)),('Optic',(.12,.80,.90))] if automaton else [('Coat',(.16,.32,.39)),('Brass',(.65,.36,.09)),('Boot',(.07,.085,.11)),('Face',(.64,.40,.23))]
    for name,col in palette:
        m=bpy.data.materials.new(name);m.diffuse_color=(*col,1);m.use_nodes=True
        p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*col,1);p.inputs['Metallic'].default_value=0
        p.inputs['Roughness'].default_value=.8
        materials.append(m)
    def tube(x,y,rings,slot,n=8):
        # rings: (height, horizontal radius, depth radius, joint weights)
        start=len(vertices)
        for z,rx,ry,ws in rings:
            for j in range(n):
                a=2*math.pi*j/n
                vertices.append((x+rx*math.cos(a),y+ry*math.sin(a),z));weights.append(ws)
        faces.append(tuple(start+j for j in reversed(range(n))));slots.append(slot)
        for k in range(len(rings)-1):
            for j in range(n):
                a=start+k*n+j;b=start+k*n+(j+1)%n
                faces.append((a,b,b+n,a+n));slots.append(slot)
        faces.append(tuple(start+(len(rings)-1)*n+j for j in range(n)));slots.append(slot)
    def rigid(x,y,z,rx,ry,h,bone,slot):
        tube(x,y,[(z-h/2,rx,ry,{bone:1}),(z+h/2,rx,ry,{bone:1})],slot)
    tube(0,0,[(.86,.20,.13,{'Root':1}),(.99,.21,.14,{'Root':.5,'Chest':.5}),
              (1.13,.22,.14,{'Chest':1}),(1.39,.235,.13,{'Chest':1}),
              (1.46,.15,.10,{'Chest':1})],0)
    rigid(0,0,1.61,.14,.12,.25,'Head',3)
    rigid(0,0,1.755,.18,.15,.09,'Head',1)
    rigid(0,.118,1.64,.12,.03,.065,'Head',2)
    rigid(0,-.155,1.24,.15,.075,.27,'Chest',1)
    for suffix,x in [('L',-.12),('R',.12)]:
        thigh='Thigh'+suffix;shin='Shin'+suffix;foot='Foot'+suffix
        tube(x,0,[(.10,.075,.08,{shin:.25,foot:.75}),(.26,.079,.085,{shin:1}),
                  (.43,.085,.085,{shin:.7,thigh:.3}),(.49,.087,.09,{shin:.3,thigh:.7}),
                  (.67,.095,.105,{thigh:1}),(.89,.105,.11,{thigh:1})],0)
        rigid(x,.045,.065,.095,.15,.13,foot,2)
        upper='UpperArm'+suffix;fore='Forearm'+suffix
        tube(x*2.15,0,[(.92,.055,.06,{fore:1}),(1.08,.066,.07,{fore:1}),
                       (1.14,.072,.073,{fore:.5,upper:.5}),(1.22,.075,.078,{upper:1}),
                       (1.40,.085,.09,{upper:1})],0)
        rigid(x*2.15,0,.91,.06,.065,.11,fore,1)
    if automaton:
        # Distinct rigid mechanical armour over the articulated weighted frame.
        rigid(0,0,1.22,.29,.17,.34,'Chest',1)
        rigid(0,.18,1.23,.12,.045,.16,'Chest',3)
        rigid(0,0,1.63,.18,.145,.24,'Head',2)
        rigid(0,.145,1.66,.145,.04,.075,'Head',3)
        for suffix,x in [('L',-.12),('R',.12)]:
            rigid(x*2.15,0,1.39,.14,.13,.17,'UpperArm'+suffix,1)
            rigid(x,0,.47,.11,.12,.13,'Shin'+suffix,1)
            rigid(x*2.15,0,1.02,.085,.09,.18,'Forearm'+suffix,2)
    mesh=bpy.data.meshes.new("AutomatonWeightedMesh" if automaton else "ExplorerWeightedMesh")
    mesh.from_pydata(vertices,[],faces);mesh.update()
    obj=bpy.data.objects.new("Automaton" if automaton else "Explorer",mesh);scene.collection.objects.link(obj)
    for m in materials:mesh.materials.append(m)
    for p,slot in zip(mesh.polygons,slots):p.material_index=slot
    groups={name:obj.vertex_groups.new(name=name) for name,_,_ in specs}
    for i,ws in enumerate(weights):
        assert abs(sum(ws.values())-1)<1e-6
        for name,value in ws.items():groups[name].add([i],value,'REPLACE')
    obj.parent=rig
    mod=obj.modifiers.new("Skeleton",'ARMATURE');mod.object=rig
    rig.animation_data_create()
    def action(name,frames,tracks):
        a=bpy.data.actions.new(name)
        rig.animation_data.action=a
        for frame_i,frame in enumerate(frames):
            for pb in rig.pose.bones:
                pb.rotation_mode='QUATERNION'
                values=tracks.get(pb.name,[0]*len(frames))
                pb.rotation_quaternion=Quaternion((1,0,0),math.radians(values[frame_i]))
                pb.keyframe_insert(data_path='rotation_quaternion',frame=frame,group=pb.name)
        # Legacy actions have fcurves; newer Blender uses layered actions.
        if hasattr(a,'fcurves'):
            for fc in a.fcurves:
                for key in fc.keyframe_points:key.interpolation='LINEAR'
        a.use_fake_user=True
        rig.animation_data.action=None
        track=rig.animation_data.nla_tracks.new()
        track.name=name
        strip=track.strips.new(name,1,a)
        track.mute=True
        return a
    idle=action('Idle',[1,25,49],{'Chest':[-2,2,-2],'UpperArmL':[3,-3,3],'UpperArmR':[-3,3,-3]})
    walk=action('Walk',[1,7,13,19,25],{'ThighL':[35,0,-35,0,35],'ThighR':[-35,0,35,0,-35],
        'ShinL':[0,-35,0,-10,0],'ShinR':[0,-10,0,-35,0],
        'UpperArmL':[-30,0,30,0,-30],'UpperArmR':[30,0,-30,0,30],
        'ForearmL':[-10,-20,-10,-5,-10],'ForearmR':[-10,-5,-10,-20,-10]})
    air=action('Air',[1,7],{'ThighL':[10,20],'ThighR':[10,20],'ShinL':[-15,-35],'ShinR':[-15,-35],
        'UpperArmL':[-15,-25],'UpperArmR':[-15,-25]})
    extra=[]
    if automaton:
        extra.append(action('Hit',[1,4,10],{'Chest':[0,-18,0],'Head':[0,-12,0],'UpperArmL':[0,-22,0],'UpperArmR':[0,-22,0]}))
        # A knee-fold collapse: lower root using keyed local translation.
        death=action('Death',[1,10,25],{'Root':[0,12,30],'Chest':[0,25,65],
            'ThighL':[0,45,75],'ThighR':[0,45,75],'ShinL':[0,-65,-110],'ShinR':[0,-65,-110],
            'UpperArmL':[0,20,45],'UpperArmR':[0,20,45]})
        rig.animation_data.action=death
        root=rig.pose.bones['Root']
        for frame,height in [(1,0),(10,-.20),(25,-.54)]:
            root.location=(0,height,0)
            root.keyframe_insert(data_path='location',frame=frame,group='Root')
        root.location=(0,0,0)
        rig.animation_data.action=None
        extra.append(death)
        if attack:
            extra.append(action('Attack',[1,5,10,16,25],{'Chest':[0,-8,8,4,0],'UpperArmL':[0,25,65,30,0],'UpperArmR':[0,25,65,30,0],'ForearmL':[0,35,15,20,0],'ForearmR':[0,35,15,20,0]}))
    # Export each action through Blender's stock exporter independently,
    # then merge animation accessors into the first GLB. This avoids
    # version-specific NLA action grouping/naming across Blender 3.x/4.x.
    for track in list(rig.animation_data.nla_tracks):rig.animation_data.nla_tracks.remove(track)
    bpy.ops.object.select_all(action='DESELECT')
    rig.select_set(True);obj.select_set(True);bpy.context.view_layer.objects.active=rig
    dest.parent.mkdir(parents=True,exist_ok=True)
    def read_glb(path):
        raw=path.read_bytes();n=struct.unpack_from('<I',raw,12)[0]
        doc=json.loads(raw[20:20+n]);binary=raw[28+n:]
        return doc,bytearray(binary[:doc['buffers'][0]['byteLength']])
    def export(a,path):
        rig.animation_data.action=a
        if automaton:rig.pose.bones['Root'].location=(0,0,0)
        scene.frame_set(1)
        opts=dict(filepath=str(path),export_format='GLB',use_selection=True,
                  export_yup=True,export_animations=True,export_skins=True,
                  export_force_sampling=True)
        props=bpy.ops.export_scene.gltf.get_rna_type().properties.keys()
        if 'export_animation_mode' in props:opts['export_animation_mode']='ACTIVE_ACTIONS'
        if 'export_nla_strips' in props:opts['export_nla_strips']=False
        if 'export_all_influences' in props:opts['export_all_influences']=False
        if 'export_frame_range' in props:opts['export_frame_range']=False
        if 'export_rest_position_armature' in props:opts['export_rest_position_armature']=True
        # Older exporters with no active-action mode may export all actions.
        if bpy.ops.export_scene.gltf(**opts)!={'FINISHED'}:raise RuntimeError("GLB export failed")
        doc,blob=read_glb(path)
        matches=[x for x in doc.get('animations',[]) if x.get('name')==a.name]
        if len(matches)!=1:
            if len(doc.get('animations',[]))==1:matches=doc['animations']
            else:raise RuntimeError("Expected one matching animation: "+a.name)
        matches[0]['name']=a.name
        doc['animations']=matches
        return doc,blob
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        doc,blob=export(idle,Path(tmp)/'idle.glb')
        for a in (walk,air,*extra):
            other,source=export(a,Path(tmp)/(a.name+'.glb'))
            node_map={n['name']:i for i,n in enumerate(doc['nodes'])}
            if len(node_map)!=len(doc['nodes']):raise RuntimeError("Duplicate node names")
            anim=other['animations'][0]
            for channel in anim['channels']:
                target=channel['target'];target['node']=node_map[other['nodes'][target['node']]['name']]
            def copy_accessor(index):
                ac=dict(other['accessors'][index]);view=dict(other['bufferViews'][ac['bufferView']])
                assert view['buffer']==0
                offset=view.get('byteOffset',0);count=view['byteLength']
                blob.extend(b'\0'*(-len(blob)%4));view['byteOffset']=len(blob)
                blob.extend(source[offset:offset+count])
                doc['bufferViews'].append(view);ac['bufferView']=len(doc['bufferViews'])-1
                doc['accessors'].append(ac);return len(doc['accessors'])-1
            for sampler in anim['samplers']:
                sampler['input']=copy_accessor(sampler['input']);sampler['output']=copy_accessor(sampler['output'])
            doc['animations'].append(anim)
        doc['buffers'][0]['byteLength']=len(blob)
        encoded=json.dumps(doc,separators=(',',':')).encode()
        encoded+=b' '*(-len(encoded)%4);blob.extend(b'\0'*(-len(blob)%4))
        dest.write_bytes(struct.pack('<4sII',b'glTF',2,28+len(encoded)+len(blob))+struct.pack('<I4s',len(encoded),b'JSON')+encoded+struct.pack('<I4s',len(blob),b'BIN\0')+blob)
    rig.animation_data.action=idle;scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(filepath=str(dest.with_suffix('.blend')))
if __name__=='__main__':
    generate(Path(sys.argv[sys.argv.index('--')+1]).resolve())
