# SPDX-License-Identifier: GPL-3.0-or-later
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generate_animated_avatar import generate as rig
from generate_combat_diagnostic import generate as scene,rg
if __name__=="__main__":
    dest=Path(sys.argv[sys.argv.index("--")+1]).resolve()
    rig(dest/"automaton.glb",automaton=True)
    rg.register()
    try:scene(dest/"enemy-diagnostic.glb",automata=True)
    finally:rg.unregister()
