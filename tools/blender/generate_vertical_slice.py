# SPDX-License-Identifier: GPL-3.0-or-later
"""First playable vertical-slice art pass; separate from diagnostics."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_combined_diagnostic import generate,rg
if __name__=="__main__":
    rg.register()
    try:generate(Path(sys.argv[sys.argv.index("--")+1]).resolve(),combat=True,slice_mode=True)
    finally:rg.unregister()
