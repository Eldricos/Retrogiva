#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Generates both runtime shader formats from the exact same GLSL source.
import argparse
import hashlib
import pathlib
import re
import subprocess
import tempfile

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--source", type=pathlib.Path, required=True)
    p.add_argument("--output", type=pathlib.Path, required=True)
    p.add_argument("--glslang", default="glslangValidator")
    p.add_argument("--cross", default="spirv-cross")
    p.add_argument("--validator", default="spirv-val")
    a = p.parse_args()
    parts = ["// SPDX-License-Identifier: GPL-3.0-or-later",
             "// Copyright (C) 2026 The Reluva contributors",
             "// Generated from GLSL; do not edit.", "#pragma once",
             "#include <cstdint>", "namespace reluva::shaders {"]
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        for stage, name in (("vert", "Vertex"), ("vert", "SkinnedVertex"), ("frag", "Fragment")):
            src = a.source / ("draw." + stage)
            spv = tmp / (name + ".spv")
            metal = tmp / (name + ".metal")
            skinned = name == "SkinnedVertex"
            parts.append("// sha256 draw." + stage + (" skinned " if skinned else " ") + digest(src))
            defines = ["-DRETROGIVA_SKINNED=1"] if skinned else []
            subprocess.run([a.glslang, "-V", "--quiet", *defines, str(src), "-o", str(spv)], check=True)
            subprocess.run([a.validator, str(spv)], check=True)
            subprocess.run([a.cross, "--msl", "--msl-version", "20000", str(spv), "--output", str(metal)], check=True)
            data = spv.read_bytes()
            if len(data) % 4 or data[:4] != bytes.fromhex("03022307"):
                raise ValueError("Invalid SPIR-V output")
            parts.append("alignas(4) inline const uint8_t kDraw" + name + "Spirv[] = {")
            for i in range(0, len(data), 16):
                parts.append("    " + ",".join(f"0x{b:02x}" for b in data[i:i+16]) + ",")
            parts.append("};")
            parts.append("inline const char kDraw" + name + "Msl[] =")
            # Adjacent raw literals avoid MSVC's per-literal size limit.
            msl = metal.read_text(encoding="utf-8")
            if skinned:
                # SDL Metal expects uniforms first, then storage buffers,
                # independent of SPIR-V descriptor-set ordering.
                for block, slot in (("Draw", 0), ("SkinPalette", 1)):
                    pattern = r"(\b" + block + r"\s*&\s*\w+\s*\[\[buffer\()\d+(\)\]\])"
                    msl, count = re.subn(pattern, lambda m: m[1]+str(slot)+m[2], msl)
                    if count != 1:
                        raise ValueError("Unexpected Metal resource binding for " + block)
            for line in msl.splitlines(keepends=True):
                if ')msl"' in line:
                    raise ValueError("Unexpected raw-string delimiter")
                parts.append('R"msl(' + line + ')msl"')
            parts.append(";")
    parts.append("} // namespace reluva::shaders")
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_text("\n".join(parts) + "\n", encoding="utf-8", newline="\n")

if __name__ == "__main__":
    main()
