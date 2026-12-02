# SPDX-License-Identifier: GPL-3.0-or-later
bl_info = {
    "name": "Retrogiva Exporter", "author": "Retrogiva contributors",
    "version": (0, 3, 0), "blender": (4, 2, 0),
    "location": "View3D > Sidebar > Retrogiva",
    "description": "Author and export static Retrogiva GLB environments",
    "category": "Import-Export",
}
import os
import tempfile
from pathlib import Path
import bpy
from bpy.props import EnumProperty, StringProperty, BoolProperty
from bpy_extras.io_utils import ExportHelper
from . import schema, lightmaps

def records(context):
    return [(o.name, o.type == "MESH", {k: o[k] for k in o.keys()}) for o in context.scene.objects]

def preflight(context):
    errors = schema.validate(records(context))
    for o in context.scene.objects:
        if o.get("rg_kind")=="point_light" and o.type!="EMPTY":
            errors.append(f"{o.name}: point light must be an Empty")
        if o.get("rg_kind")=="particle_emitter" and o.type!="EMPTY":
            errors.append(f"{o.name}: particle emitter must be an Empty")
        if o.type == "ARMATURE" or (o.type == "MESH" and o.data.shape_keys):
            errors.append(f"{o.name}: static geometry only")
        if o.type == "MESH":
            for slot in o.material_slots:
                if slot.material and slot.material.name.startswith("RG_LM_") and len(o.data.uv_layers) < 2:
                    errors.append(f"{o.name}: lightmap needs two UV layers")
    return errors

class RG_OT_tag(bpy.types.Operator):
    bl_idname = "retrogiva.tag"
    bl_label = "Assign Classification"
    bl_options = {"REGISTER", "UNDO"}
    kind: EnumProperty(items=[(k, k.replace("_", " ").title(), "") for k in schema.KINDS])
    @classmethod
    def poll(cls, context):
        return context.object is not None
    def execute(self, context):
        o = context.object
        used = {x.get("rg_id") for x in context.scene.objects if x != o and isinstance(x.get("rg_id"), str)}
        ident = o.get("rg_id")
        if not schema.identifier(ident) or ident in used:
            ident = schema.new_id(o.name, used)
        # Remove only obsolete known fields, never unrelated custom properties.
        allowed = {"rg_room", "rg_visible"}
        if self.kind == "portal": allowed.add("rg_room_to")
        if self.kind in ("door", "keycard_reader"): allowed.add("rg_key")
        if self.kind in ("trigger", "keycard_reader"): allowed.add("rg_target")
        if self.kind=="trigger": allowed.update(schema.TRIGGER_FIELDS)
        if self.kind in schema.RESOURCE: allowed.add("rg_resource")
        if self.kind == "point_light": allowed.update(schema.LIGHT_FIELDS)
        for key in schema.FIELDS[3:]+schema.LIGHT_FIELDS+schema.TRIGGER_FIELDS:
            if key not in allowed and key in o: del o[key]
        o["rg_version"], o["rg_kind"], o["rg_id"] = 1, self.kind, ident
        o["rg_visible"] = int(self.kind in schema.VISIBLE)
        if self.kind=="particle_emitter" and o.get("rg_resource") not in ("steam","motes"): o["rg_resource"]="steam"
        if self.kind=="point_light":
            for key,value in schema.LIGHT_DEFAULTS.items():
                if key not in o: o[key]=value
        return {"FINISHED"}
    def invoke(self, context, event):
        current = context.object.get("rg_kind")
        if current in schema.KINDS: self.kind = current
        return context.window_manager.invoke_props_dialog(self)

class RG_OT_property(bpy.types.Operator):
    bl_idname = "retrogiva.property"
    bl_label = "Edit Metadata"
    bl_options = {"REGISTER", "UNDO"}
    field: StringProperty()
    value: StringProperty()
    @classmethod
    def poll(cls, context):
        return context.object is not None
    def execute(self, context):
        if self.field not in schema.FIELDS[2:]+schema.LIGHT_FIELDS+schema.TRIGGER_FIELDS:
            return {"CANCELLED"}
        o = context.object
        if self.field in schema.LIGHT_FIELDS:
            try:
                value=self.value if self.field=="rg_light_motion" else float(self.value)
                props={k:o[k] for k in o.keys()}
                props[self.field]=value
                test={k:v for k,v in props.items() if k in schema.LIGHT_FIELDS}
                test.update(rg_version=1,rg_id="light",rg_kind="point_light")
                if o.get("rg_kind")!="point_light" or schema.validate([("light",False,test)]):
                    raise ValueError("invalid light property")
                o[self.field]=value
            except (ValueError,TypeError) as exc:
                self.report({"ERROR"},str(exc));return {"CANCELLED"}
        elif self.field == "rg_visible":
            if self.value not in ("0", "1"):
                self.report({"ERROR"}, "Visibility must be 0 or 1")
                return {"CANCELLED"}
            o[self.field] = int(self.value)
        elif not self.value and self.field != "rg_id":
            if self.field in o: del o[self.field]
        elif schema.identifier(self.value):
            o[self.field] = self.value
        else:
            self.report({"ERROR"}, "Use 1–128 ASCII identifier characters")
            return {"CANCELLED"}
        return {"FINISHED"}
    def invoke(self, context, event):
        self.value = str(context.object.get(self.field, ""))
        return context.window_manager.invoke_props_dialog(self)

class RG_OT_clear(bpy.types.Operator):
    bl_idname = "retrogiva.clear"
    bl_label = "Remove Retrogiva Metadata"
    bl_options = {"REGISTER", "UNDO"}
    @classmethod
    def poll(cls, context):
        return context.object is not None
    def execute(self, context):
        for key in schema.FIELDS+schema.LIGHT_FIELDS+schema.TRIGGER_FIELDS:
            if key in context.object: del context.object[key]
        return {"FINISHED"}

class RG_OT_validate(bpy.types.Operator):
    bl_idname = "retrogiva.validate"
    bl_label = "Validate Scene"
    def execute(self, context):
        errors = preflight(context)
        for message in errors: print("RETROGIVA ERROR:", message)
        if errors:
            self.report({"ERROR"}, f"{len(errors)} errors: {errors[0]}")
            return {"CANCELLED"}
        self.report({"INFO"}, f"Preflight passed: {len(context.scene.objects)} objects")
        return {"FINISHED"}

class RG_OT_export(bpy.types.Operator, ExportHelper):
    bl_idname = "retrogiva.export_glb"
    bl_label = "Export Retrogiva GLB"
    filename_ext = ".glb"
    filter_glob: StringProperty(default="*.glb", options={"HIDDEN"})
    def execute(self, context):
        errors = preflight(context)
        if errors:
            for message in errors: print("RETROGIVA ERROR:", message)
            self.report({"ERROR"}, errors[0])
            return {"CANCELLED"}
        dest = Path(bpy.path.abspath(self.filepath))
        try:
            # Temporary export in destination directory; never replace a good
            # file on validation failure. No custom Blender mesh mutations.
            with tempfile.TemporaryDirectory(prefix=".retrogiva-", dir=dest.parent) as tmp:
                path = Path(tmp) / "scene.glb"
                options = dict(filepath=str(path), export_format="GLB", export_extras=True,
                               export_yup=True, export_animations=False, export_skins=False,
                               export_morph=False, export_texcoords=True, export_normals=True,
                               export_materials="EXPORT", export_image_format="AUTO",
                               use_selection=False, use_visible=False, use_renderable=False,
                               use_active_scene=True, export_draco_mesh_compression_enable=False)
                # Blender 4.x minor versions differ; mandatory options must exist.
                props = bpy.ops.export_scene.gltf.get_rna_type().properties
                missing = [key for key in options if key not in props]
                if missing:
                    raise ValueError("unsupported Blender exporter options: " + ", ".join(missing))
                if "export_gpu_instances" in props: options["export_gpu_instances"] = False
                result = bpy.ops.export_scene.gltf(**options)
                if "FINISHED" not in result: raise ValueError("Blender export cancelled")
                atlases = {}
                for o in context.scene.objects:
                    if o.type != "MESH":
                        continue
                    for slot in o.material_slots:
                        mat = slot.material
                        if mat and mat.name.startswith("RG_LM_") and "rg_lightmap_png" in mat:
                            source=mat["rg_lightmap_png"]
                            if not isinstance(source,str) or not source:
                                raise ValueError("rg_lightmap_png must be a PNG file path")
                            atlases[mat.name]=str(Path(bpy.path.abspath(source,library=mat.library)).resolve())
                lightmaps.embed(path,atlases)
                doc = schema.read_glb(path)
                errors = schema.validate_document(doc)
                # Ensure no tagged object was silently omitted by exporter.
                expected = {o.get("rg_id") for o in context.scene.objects if o.get("rg_version") == 1}
                actual = {n.get("extras", {}).get("rg_id") for n in doc.get("nodes", []) if isinstance(n.get("extras"), dict)}
                if not expected <= actual: errors.append("export omitted tagged objects")
                if errors: raise ValueError("; ".join(errors[:8]))
                os.replace(path, dest)
            self.report({"INFO"}, f"Exported {len(doc.get('nodes', []))} nodes, {len(doc.get('meshes', []))} meshes")
            return {"FINISHED"}
        except (OSError, ValueError, RuntimeError, TypeError) as exc:
            self.report({"ERROR"}, str(exc))
            return {"CANCELLED"}

class RG_PT_panel(bpy.types.Panel):
    bl_label = "Retrogiva"
    bl_idname = "RG_PT_panel"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Retrogiva"
    def draw(self, context):
        layout = self.layout
        o = context.object
        if o:
            layout.label(text=o.name)
            layout.operator("retrogiva.tag")
            kind = o.get("rg_kind")
            if kind in schema.KINDS:
                layout.label(text=kind.replace("_", " ").title())
                fields = ["rg_id", "rg_room", "rg_visible"]
                if kind == "portal": fields.append("rg_room_to")
                if kind in ("door", "keycard_reader"): fields.append("rg_key")
                if kind in ("keycard_reader", "trigger"): fields.append("rg_target")
                if kind=="trigger": fields.extend(schema.TRIGGER_FIELDS)
                if kind in schema.RESOURCE: fields.append("rg_resource")
                if kind=="point_light": fields.extend(schema.LIGHT_FIELDS)
                for field in fields:
                    op = layout.operator("retrogiva.property", text=f"{field[3:]}: {o.get(field, '(unset)')}")
                    op.field = field
                layout.operator("retrogiva.clear")
        layout.separator()
        layout.operator("retrogiva.validate")
        layout.operator("retrogiva.export_glb")

CLASSES = (RG_OT_tag, RG_OT_property, RG_OT_clear, RG_OT_validate, RG_OT_export, RG_PT_panel)
def register():
    for cls in CLASSES: bpy.utils.register_class(cls)
def unregister():
    for cls in reversed(CLASSES): bpy.utils.unregister_class(cls)
if __name__ == "__main__": register()
