# SPDX-License-Identifier: GPL-3.0-or-later
"""Embed explicitly authored RGB PNG atlases without Blender's AO repacking."""
import json
import struct
from .schema import LIMIT

def embed(path, atlases):
    if not atlases:
        return
    data = path.read_bytes()
    if not 20 <= len(data) <= LIMIT or struct.unpack_from("<4sII", data) != (b"glTF", 2, len(data)):
        raise ValueError("invalid GLB header")
    n, kind = struct.unpack_from("<I4s", data, 12)
    end = 20 + n
    if kind != b"JSON" or n % 4 or end + 8 > len(data):
        raise ValueError("invalid GLB JSON")
    doc = json.loads(data[20:end])
    size, kind = struct.unpack_from("<I4s", data, end)
    if kind != b"BIN\x00" or end + 8 + size != len(data) or len(doc.get("buffers", [])) != 1:
        raise ValueError("expected one embedded GLB buffer")
    buf = doc["buffers"][0]
    if "uri" in buf or not 0 <= size - buf["byteLength"] <= 3:
        raise ValueError("invalid embedded buffer")
    binary = bytearray(data[end+8:end+8+buf["byteLength"]])
    views = doc.setdefault("bufferViews", [])
    images = doc.setdefault("images", [])
    textures = doc.setdefault("textures", [])
    cache = {}
    used = set()
    for mat in doc.get("materials", []):
        name = mat.get("name")
        if name not in atlases:
            continue
        source = atlases[name]
        if source not in cache:
            with open(source, "rb") as f:
                png = f.read(LIMIT+1)
            if len(png) < 33 or png[:8] != b"\x89PNG\r\n\x1a\n" or png[8:16] != b"\x00\x00\x00\x0dIHDR":
                raise ValueError("RGB lightmap must be PNG")
            width,height,depth,color = struct.unpack_from(">IIBB",png,16)
            if not (1 <= width <= 4096 and 1 <= height <= 4096 and depth == 8 and color in (2,6)):
                raise ValueError("RGB lightmap must be 8-bit RGB/RGBA PNG, at most 4096x4096")
            binary.extend(b"\x00" * (-len(binary)%4))
            if len(binary)+len(png)>LIMIT:
                raise ValueError("lightmap exceeds GLB budget")
            views.append(dict(buffer=0,byteOffset=len(binary),byteLength=len(png)))
            binary.extend(png)
            images.append(dict(bufferView=len(views)-1,mimeType="image/png"))
            textures.append(dict(source=len(images)-1))
            cache[source]=len(textures)-1
        extras=mat.setdefault("extras",{})
        if not isinstance(extras,dict):
            raise ValueError("invalid material extras")
        extras.pop("rg_lightmap_png",None)  # never publish local file paths
        extras["rg_lightmap_texture"]=cache[source]
        mat.pop("occlusionTexture",None)
        used.add(name)
    if used != set(atlases):
        raise ValueError("export omitted an authored RGB lightmap material")
    buf["byteLength"]=len(binary)
    binary.extend(b"\x00"*(-len(binary)%4))
    raw=json.dumps(doc,separators=(",",":"),ensure_ascii=True).encode("utf-8")
    raw+=b" "*(-len(raw)%4)
    length=28+len(raw)+len(binary)
    if length>LIMIT:
        raise ValueError("GLB exceeds size limit")
    path.write_bytes(struct.pack("<4sII",b"glTF",2,length)+struct.pack("<I4s",len(raw),b"JSON")+raw+
                     struct.pack("<I4s",len(binary),b"BIN\x00")+binary)
