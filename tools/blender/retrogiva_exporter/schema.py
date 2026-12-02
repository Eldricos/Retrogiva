# SPDX-License-Identifier: GPL-3.0-or-later
"""Blender-independent authoring rules and GLB metadata checks."""
import json
import re
import struct
import math

KINDS = ("render", "room", "portal", "collision", "player_spawn", "enemy_spawn",
         "door", "keycard_reader", "trigger", "pickup", "navigation", "audio_emitter", "point_light", "elevator", "particle_emitter")
MESH = {"render", "room", "portal", "collision", "door", "trigger", "navigation", "elevator"}
VISIBLE = {"render", "door", "keycard_reader", "pickup", "elevator"}
RESOURCE = {"enemy_spawn", "pickup", "audio_emitter", "particle_emitter"}
FIELDS = ("rg_version", "rg_kind", "rg_id", "rg_room", "rg_room_to", "rg_target",
          "rg_key", "rg_resource", "rg_visible")
TRIGGER_FIELDS = ("rg_trigger_mode", "rg_trigger_action")
TRIGGER_DEFAULTS = dict(zip(TRIGGER_FIELDS,("enter","open")))
LIGHT_FIELDS = ("rg_light_r","rg_light_g","rg_light_b","rg_light_radius","rg_light_intensity","rg_light_low","rg_light_hz","rg_light_motion")
LIGHT_DEFAULTS = dict(zip(LIGHT_FIELDS,(1.,1.,1.,4.,1.,.4,2.,"steady")))
LIMIT = 64 * 1024 * 1024

def identifier(value):
    return isinstance(value, str) and re.fullmatch(r"[A-Za-z0-9_.-]{1,128}", value) is not None

def new_id(name, used):
    base = re.sub(r"[^A-Za-z0-9_.-]", "_", name)[:110] or "object"
    result, suffix = base, 2
    while result in used:
        result = f"{base}_{suffix}"
        suffix += 1
    return result

def validate(records):
    """Records: (label, has_mesh, custom_properties). Return all errors."""
    errors, ids, tagged = [], {}, []
    for label, mesh, extras in records:
        p = {k: v for k, v in extras.items() if k.startswith("rg_")}
        if not p:
            continue
        def err(message):
            errors.append(f"{label}: {message}")
        if set(p) - set(FIELDS) - set(LIGHT_FIELDS) - set(TRIGGER_FIELDS):
            err("unknown rg_ property")
        if type(p.get("rg_version")) is not int or p["rg_version"] != 1:
            err("rg_version must be integer 1")
        kind, ident = p.get("rg_kind"), p.get("rg_id")
        if not isinstance(kind, str) or kind not in KINDS:
            err("invalid rg_kind")
            continue
        if not identifier(ident):
            err("invalid rg_id")
            continue
        if ident in ids:
            err(f"duplicate ID {ident}")
        else:
            ids[ident] = p
        tagged.append((label, p))
        for field in FIELDS[3:-1]:
            if field in p and not identifier(p[field]):
                err(f"invalid {field}")
        if "rg_visible" in p and not (type(p["rg_visible"]) in (bool, int) and p["rg_visible"] in (0, 1)):
            err("rg_visible must be boolean or 0/1")
        if set(p)&set(TRIGGER_FIELDS):
            if kind!="trigger" or not p.get("rg_target"): err("trigger properties require trigger and target")
            if p.get("rg_trigger_mode","enter") not in ("enter","exit","hold","once"): err("invalid trigger mode")
            if p.get("rg_trigger_action","open") not in ("open","close","toggle"): err("invalid trigger action")
            if p.get("rg_trigger_mode")=="hold" and p.get("rg_trigger_action")=="toggle": err("hold trigger cannot toggle")
        if kind == "point_light":
            if mesh or p.get("rg_visible",0): err("point light requires invisible nonmesh helper")
            for field in LIGHT_FIELDS[:-1]:
                value=p.get(field,LIGHT_DEFAULTS[field])
                lo,hi=(.01,1000) if field=="rg_light_radius" else (0,60) if field=="rg_light_hz" else (0,1)
                if type(value) not in (float,int) or not math.isfinite(value) or not lo<=value<=hi:
                    err(f"invalid {field}")
            if p.get("rg_light_motion","steady") not in ("steady","flicker","pulse"): err("invalid light motion")
        elif set(p)&set(LIGHT_FIELDS): err("light properties require point_light")
        if kind == "particle_emitter" and (mesh or p.get("rg_visible",0) or p.get("rg_resource") not in ("steam","motes")):
            err("particle emitter requires invisible nonmesh helper and steam/motes preset")
        if kind in MESH and not mesh:
            err("kind requires mesh")
        if kind == "portal":
            if not p.get("rg_room") or not p.get("rg_room_to") or p["rg_room"] == p["rg_room_to"]:
                err("portal requires distinct rooms")
        elif "rg_room_to" in p:
            err("rg_room_to is portal-only")
        if kind == "keycard_reader" and (not p.get("rg_target") or not p.get("rg_key")):
            err("reader requires door target and key")
        if "rg_key" in p and kind not in ("door", "keycard_reader"):
            err("unexpected key")
        if "rg_target" in p and kind not in ("keycard_reader", "trigger"):
            err("unexpected target")
        if kind in RESOURCE and not p.get("rg_resource"):
            err("resource required")
        if kind not in RESOURCE and "rg_resource" in p:
            err("unexpected resource")
    for label, p in tagged:
        for field in ("rg_room", "rg_room_to", "rg_target"):
            if field not in p or not identifier(p[field]):
                continue
            target = ids.get(p[field])
            required = "room" if field != "rg_target" else "door" if p["rg_kind"] == "keycard_reader" else None
            if not target or p[field] == p["rg_id"] or (required and target["rg_kind"] != required):
                errors.append(f"{label}: invalid {field} reference")
            elif field == "rg_target" and p["rg_kind"] == "trigger" and target["rg_kind"] not in ("door","elevator"):
                errors.append(f"{label}: trigger target must be door or elevator")
            elif field == "rg_target" and p["rg_kind"] == "keycard_reader" and target.get("rg_key", p.get("rg_key")) != p.get("rg_key"):
                errors.append(f"{label}: reader key conflicts with door")
    return errors

def read_glb(path):
    with open(path, "rb") as file:
        data = file.read(LIMIT + 1)
    if not 20 <= len(data) <= LIMIT or struct.unpack_from("<4sII", data) != (b"glTF", 2, len(data)):
        raise ValueError("invalid GLB header or size")
    size, kind = struct.unpack_from("<I4s", data, 12)
    if kind != b"JSON" or size > len(data) - 20 or size % 4:
        raise ValueError("invalid JSON chunk")
    return json.loads(data[20:20+size])

def validate_document(doc):
    """Structural preflight; native importer is the final authority."""
    errors = []
    nodes = doc.get("nodes", [])
    meshes = doc.get("meshes", [])
    materials = doc.get("materials", [])
    if not meshes:
        errors.append("no mesh geometry")
    if doc.get("skins") or doc.get("animations"):
        errors.append("static assets only")
    if set(doc.get("extensionsRequired", [])) - {"KHR_materials_unlit", "KHR_materials_emissive_strength"}:
        errors.append("unsupported required extension")
    for image in doc.get("images", []):
        if "uri" in image or "bufferView" not in image or image.get("mimeType") not in ("image/png", "image/jpeg"):
            errors.append("images must be embedded PNG/JPEG")
    records = [(n.get("name", str(i)), "mesh" in n, n.get("extras", {}) if isinstance(n.get("extras"), dict) else {}) for i,n in enumerate(nodes)]
    errors.extend(validate(records))
    for i, mat in enumerate(materials):
        if mat.get("name", "").startswith("RG_LM_"):
            lm = mat.get("occlusionTexture", {})
            extras = mat.get("extras", {})
            rgb = extras.get("rg_lightmap_texture") if isinstance(extras,dict) else None
            invalid = mat.get("alphaMode","OPAQUE") != "OPAQUE" or "KHR_materials_unlit" in mat.get("extensions",{})
            if isinstance(extras,dict) and "rg_lightmap_texture" in extras:
                textures, images = doc.get("textures",[]),doc.get("images",[])
                invalid |= type(rgb) is not int or not 0 <= rgb < len(textures) or "occlusionTexture" in mat
                if not invalid:
                    index=textures[rgb].get("source")
                    invalid |= type(index) is not int or not 0 <= index < len(images)
                    if not invalid: invalid |= images[index].get("mimeType") != "image/png"
            else:
                invalid |= lm.get("texCoord") != 1 or lm.get("strength",1) != 1 or "index" not in lm or bool(lm.get("extensions"))
            if invalid: errors.append(f"material {i}: invalid lightmap association")
    for mesh in meshes:
        for p in mesh.get("primitives", []):
            if p.get("mode", 4) != 4 or p.get("targets"):
                errors.append("triangle geometry without morph targets required")
            idx = p.get("material", -1)
            if 0 <= idx < len(materials) and materials[idx].get("name", "").startswith("RG_LM_") and "TEXCOORD_1" not in p.get("attributes", {}):
                errors.append("lightmapped primitive missing TEXCOORD_1")
    return errors
