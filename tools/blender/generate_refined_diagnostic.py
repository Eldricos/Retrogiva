# SPDX-License-Identifier: GPL-3.0-or-later
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_animated_avatar import generate as rig
from generate_crossroom_diagnostic import generate as scene,rg
if __name__=="__main__":
    dest=Path(sys.argv[sys.argv.index("--")+1]).resolve()
    rig(dest/"automaton-refined.glb",automaton=True,attack=True)
    rg.register()
    try:scene(dest/"refined-diagnostic.glb",refined=True)
    finally:rg.unregister()
