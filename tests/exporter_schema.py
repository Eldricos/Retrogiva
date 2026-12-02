# SPDX-License-Identifier: GPL-3.0-or-later
import importlib.util
import pathlib
import tempfile
import unittest
import json
import struct
import subprocess
import sys
ROOT = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("schema", ROOT/"tools/blender/retrogiva_exporter/schema.py")
schema = importlib.util.module_from_spec(spec)
spec.loader.exec_module(schema)

def props(kind, ident, **kw):
    return dict(rg_version=1, rg_kind=kind, rg_id=ident, **kw)

class Tests(unittest.TestCase):
    def test_ids(self):
        self.assertEqual(schema.new_id("Room A", {"Room_A", "Room_A_2"}), "Room_A_3")
        self.assertFalse(schema.identifier("bad id"))
    def test_refs(self):
        records = [("room",True,props("room","a")),("door",True,props("door","d",rg_room="a",rg_key="red")),
                   ("reader",False,props("keycard_reader","r",rg_target="d",rg_key="red"))]
        self.assertEqual(schema.validate(records), [])
        records[-1][2]["rg_key"] = "blue"
        self.assertTrue(schema.validate(records))
    def test_elevator(self):
        self.assertEqual(schema.validate([("lift",True,props("elevator","lift"))]),[])
        self.assertTrue(schema.validate([("lift",False,props("elevator","lift"))]))
        self.assertIn("elevator",schema.VISIBLE)
    def test_triggers(self):
        door=("door",True,props("door","d"))
        trigger=props("trigger","t",rg_target="d",rg_trigger_mode="hold",rg_trigger_action="open")
        self.assertEqual(schema.validate([door,("trigger",True,trigger)]),[])
        self.assertTrue(schema.validate([door,("trigger",True,dict(trigger,rg_trigger_action="toggle"))]))
        self.assertTrue(schema.validate([door,("trigger",True,dict(trigger,rg_trigger_mode="bogus"))]))
        self.assertTrue(schema.validate([("render",True,props("render","d")),("trigger",True,trigger)]))
    def test_types(self):
        self.assertTrue(schema.validate([("bad",False,props("room","a"))]))
        self.assertTrue(schema.validate([("bad",True,props("render","a",rg_visible=2))]))
        self.assertTrue(schema.validate([("bad",True,dict(rg_version=True,rg_kind="render",rg_id="a"))]))
    def test_lightmap(self):
        doc = {"meshes":[{"primitives":[{"material":0,"attributes":{"POSITION":0}}]}],
               "materials":[{"name":"RG_LM_Wall","occlusionTexture":{"index":0,"texCoord":1}}]}
        self.assertTrue(schema.validate_document(doc))
        doc["meshes"][0]["primitives"][0]["attributes"]["TEXCOORD_1"] = 1
        self.assertEqual(schema.validate_document(doc), [])
    def test_rgb_lightmap(self):
        doc={"meshes":[{"primitives":[{"material":0,"attributes":{"POSITION":0,"TEXCOORD_1":1}}]}],
             "materials":[{"name":"RG_LM_A","extras":{"rg_lightmap_texture":0}}],
             "textures":[{"source":0}],"images":[{"bufferView":0,"mimeType":"image/png"}]}
        self.assertEqual(schema.validate_document(doc),[])
        for value in (-1,1,True,0.0):
            doc["materials"][0]["extras"]["rg_lightmap_texture"]=value
            self.assertTrue(schema.validate_document(doc))
        doc["materials"][0]["extras"]["rg_lightmap_texture"]=0
        doc["materials"][0]["occlusionTexture"]={"index":0,"texCoord":1}
        self.assertTrue(schema.validate_document(doc))
    def test_point_light(self):
        light=props("point_light","lamp",rg_light_radius=3,rg_light_motion="pulse")
        self.assertEqual(schema.validate([("lamp",False,light)]),[])
        self.assertTrue(schema.validate([("lamp",True,light)]))
        for value in (0,-1,1001,True,float("nan")):
            self.assertTrue(schema.validate([("lamp",False,dict(light,rg_light_radius=value))]))
        self.assertTrue(schema.validate([("lamp",False,dict(light,rg_light_motion="unknown"))]))
    def test_particle_emitter(self):
        p=props("particle_emitter","vent",rg_resource="steam")
        self.assertEqual(schema.validate([("vent",False,p)]),[])
        self.assertTrue(schema.validate([("vent",True,p)]))
        self.assertTrue(schema.validate([("vent",False,dict(p,rg_visible=1))]))
        self.assertTrue(schema.validate([("vent",False,dict(p,rg_resource="unknown"))]))
    def test_glb(self):
        doc = {"asset":{"version":"2.0"}}
        raw = json.dumps(doc).encode()
        raw += b" " * (-len(raw)%4)
        with tempfile.TemporaryDirectory() as tmp:
            p = pathlib.Path(tmp)/"a.glb"
            p.write_bytes(struct.pack("<4sIII4s",b"glTF",2,20+len(raw),len(raw),b"JSON")+raw)
            self.assertEqual(schema.read_glb(p), doc)
            p.write_bytes(b"bad")
            with self.assertRaises(ValueError): schema.read_glb(p)
if __name__ == "__main__": unittest.main()
