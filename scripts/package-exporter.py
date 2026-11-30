# SPDX-License-Identifier: GPL-3.0-or-later
import pathlib
import zipfile
root = pathlib.Path(__file__).resolve().parents[1]
out = root/"generated/retrogiva-exporter.zip"
out.parent.mkdir(exist_ok=True)
with zipfile.ZipFile(out,"w",zipfile.ZIP_DEFLATED) as z:
    for name in ("__init__.py","schema.py","lightmaps.py","README.md"):
        z.write(root/"tools/blender/retrogiva_exporter"/name,"retrogiva_exporter/"+name)
    z.write(root/"LICENSE","retrogiva_exporter/LICENSE")
print(out)
