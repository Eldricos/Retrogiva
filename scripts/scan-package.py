# SPDX-License-Identifier: GPL-3.0-or-later
"""Verify the Windows candidate, scan its exact bytes, then finalize reports."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from datetime import datetime, timezone

def digest(path):
    return hashlib.file_digest(path.open("rb"), "sha256").hexdigest()

def inventory(root):
    result = {}
    for path in root.rglob("*"):
        if path.is_symlink():
            raise ValueError(f"Symlink in candidate: {path}")
        if path.is_file():
            result[path.relative_to(root).as_posix()] = digest(path)
        elif not path.is_dir():
            raise ValueError(f"Nonregular file: {path}")
    return result

def verify(root):
    actual = inventory(root)
    actual.pop("SHA256SUMS.txt")
    expected = {}
    for line in (root / "SHA256SUMS.txt").read_text(encoding="ascii").splitlines():
        match = re.fullmatch(r"([0-9a-f]{64})  (.+)", line)
        if not match or match[2] in expected:
            raise ValueError("Malformed checksum manifest")
        expected[match[2]] = match[1]
    if actual != expected or "retrogiva.exe" not in actual or "retrogiva-tool.exe" not in actual:
        raise ValueError("Candidate inventory or checksums differ")
    meta = json.loads((root / "BUILD-PROVENANCE.json").read_text(encoding="utf-8-sig"))
    if meta["executable_sha256"] != actual["retrogiva.exe"]:
        raise ValueError("Executable provenance mismatch")
    if meta["tool_sha256"] != actual["retrogiva-tool.exe"]:
        raise ValueError("Tool provenance mismatch")
    if meta["scene_sha256"] != actual.get("steampunk-diagnostic.glb"):
        raise ValueError("Diagnostic scene provenance mismatch")
    if "walk-diagnostic.glb" not in actual or meta["walk_scene_sha256"] != actual["walk-diagnostic.glb"]:
        raise ValueError("Walk scene provenance mismatch")
    if "avatar.glb" not in actual or meta["avatar_sha256"] != actual["avatar.glb"]:
        raise ValueError("Avatar provenance mismatch")
    if "blender-avatar.glb" not in actual or meta["blender_avatar_sha256"] != actual["blender-avatar.glb"]:
        raise ValueError("Blender avatar provenance mismatch")
    if "interaction-diagnostic.glb" not in actual or meta["interaction_scene_sha256"] != actual["interaction-diagnostic.glb"]:
        raise ValueError("Interaction scene provenance mismatch")
    if "combined-diagnostic.glb" not in actual or meta["combined_scene_sha256"] != actual["combined-diagnostic.glb"]:
        raise ValueError("Combined scene provenance mismatch")
    if "combat-diagnostic.glb" not in actual or meta["combat_scene_sha256"] != actual["combat-diagnostic.glb"]:
        raise ValueError("Combat scene provenance mismatch")
    if "automaton.glb" not in actual or meta["automaton_sha256"] != actual["automaton.glb"]:
        raise ValueError("Automaton provenance mismatch")
    if "enemy-diagnostic.glb" not in actual or meta["enemy_scene_sha256"] != actual["enemy-diagnostic.glb"]:
        raise ValueError("Enemy scene provenance mismatch")
    if "navigation-diagnostic.glb" not in actual or meta["navigation_scene_sha256"] != actual["navigation-diagnostic.glb"]:
        raise ValueError("Navigation scene provenance mismatch")
    if "route-diagnostic.glb" not in actual or meta["route_scene_sha256"] != actual["route-diagnostic.glb"]:
        raise ValueError("Route scene provenance mismatch")
    if "behaviour-diagnostic.glb" not in actual or meta["behaviour_scene_sha256"] != actual["behaviour-diagnostic.glb"]:
        raise ValueError("Behaviour scene provenance mismatch")
    if "integrated-diagnostic.glb" not in actual or meta["integrated_scene_sha256"] != actual["integrated-diagnostic.glb"]:
        raise ValueError("Integrated scene provenance mismatch")
    if "vertical-slice.glb" not in actual or meta["vertical_slice_sha256"] != actual["vertical-slice.glb"]:
        raise ValueError("Vertical slice provenance mismatch")
    if "game-audio-diagnostic.glb" not in actual or meta["game_audio_scene_sha256"] != actual["game-audio-diagnostic.glb"]:
        raise ValueError("Gameplay audio scene provenance mismatch")
    if "audio-diagnostic.glb" not in actual or meta["audio_scene_sha256"] != actual["audio-diagnostic.glb"]:
        raise ValueError("Audio scene provenance mismatch")
    if "effects-diagnostic.glb" not in actual or meta["effects_scene_sha256"] != actual["effects-diagnostic.glb"]:
        raise ValueError("Effects scene provenance mismatch")
    if "refined-diagnostic.glb" not in actual or meta["refined_scene_sha256"] != actual["refined-diagnostic.glb"]:
        raise ValueError("Refined scene provenance mismatch")
    if "automaton-refined.glb" not in actual or meta["refined_rig_sha256"] != actual["automaton-refined.glb"]:
        raise ValueError("Refined rig provenance mismatch")
    if "crossroom-diagnostic.glb" not in actual or meta["crossroom_scene_sha256"] != actual["crossroom-diagnostic.glb"]:
        raise ValueError("Crossroom scene provenance mismatch")
    if meta["commit"] != os.environ["GITHUB_SHA"] or meta["run_id"] != os.environ["GITHUB_RUN_ID"]:
        raise ValueError("Candidate is from a different build")
    if meta["defender_status"] not in ("clean", "unavailable"):
        raise ValueError("Unexpected Defender status")
    if meta["defender_status"] == "clean" and meta["defender_scan_exit_code"] != 0:
        raise ValueError("Defender scan not clean")
    return actual, meta

def main():
    root = Path(sys.argv[1]).resolve()
    db = Path(sys.argv[2]).resolve()
    before, meta = verify(root)
    version = subprocess.check_output(["clamscan", "--database", str(db), "--version"], text=True).strip()
    scan = subprocess.run(["clamscan", "--database", str(db), "--recursive", "--infected", str(root)],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    print(version)
    print(scan.stdout)
    if scan.returncode != 0:
        raise SystemExit(f"ClamAV detected a threat or failed (exit {scan.returncode}); no final package")
    if not re.search(r"(?m)^Infected files:\s*0\s*$", scan.stdout):
        raise ValueError("Missing clean scan summary")
    count = re.search(r"(?m)^Scanned files:\s*(\d+)\s*$", scan.stdout)
    if not count or int(count[1]) < len(before) + 1:
        raise ValueError("Incomplete scan")
    after, _ = verify(root)
    if before != after:
        raise ValueError("Candidate changed during scan")
    (root / "CLAMAV-SCAN.txt").write_text(version + "\n" + scan.stdout, encoding="utf-8")
    meta["clamav_version"] = version
    meta["clamav_scan_exit_code"] = scan.returncode
    meta["clamav_scan_utc"] = datetime.now(timezone.utc).isoformat()
    meta["clamav_scanned_executable_sha256"] = before["retrogiva.exe"]
    meta["clamav_scanned_tool_sha256"] = before["retrogiva-tool.exe"]
    meta["clamav_scanned_scene_sha256"] = before["steampunk-diagnostic.glb"]
    meta["clamav_scanned_walk_scene_sha256"] = before["walk-diagnostic.glb"]
    meta["clamav_scanned_avatar_sha256"] = before["avatar.glb"]
    meta["clamav_scanned_blender_avatar_sha256"] = before["blender-avatar.glb"]
    meta["clamav_scanned_interaction_scene_sha256"] = before["interaction-diagnostic.glb"]
    meta["clamav_scanned_vertical_slice_sha256"] = before["vertical-slice.glb"]
    meta["clamav_scanned_game_audio_scene_sha256"] = before["game-audio-diagnostic.glb"]
    meta["clamav_scanned_audio_scene_sha256"] = before["audio-diagnostic.glb"]
    meta["clamav_scanned_effects_scene_sha256"] = before["effects-diagnostic.glb"]
    meta["clamav_scanned_refined_scene_sha256"] = before["refined-diagnostic.glb"]
    meta["clamav_scanned_refined_rig_sha256"] = before["automaton-refined.glb"]
    meta["clamav_scanned_crossroom_scene_sha256"] = before["crossroom-diagnostic.glb"]
    meta["clamav_scanned_integrated_scene_sha256"] = before["integrated-diagnostic.glb"]
    meta["clamav_scanned_behaviour_scene_sha256"] = before["behaviour-diagnostic.glb"]
    meta["clamav_scanned_route_scene_sha256"] = before["route-diagnostic.glb"]
    meta["clamav_scanned_navigation_scene_sha256"] = before["navigation-diagnostic.glb"]
    meta["clamav_scanned_automaton_sha256"] = before["automaton.glb"]
    meta["clamav_scanned_enemy_scene_sha256"] = before["enemy-diagnostic.glb"]
    meta["clamav_scanned_combat_scene_sha256"] = before["combat-diagnostic.glb"]
    meta["clamav_scanned_combined_scene_sha256"] = before["combined-diagnostic.glb"]
    (root / "BUILD-PROVENANCE.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    final = inventory(root)
    final.pop("SHA256SUMS.txt")
    (root / "SHA256SUMS.txt").write_text("".join(f"{h}  {p}\n" for p,h in sorted(final.items())), encoding="ascii")
    print("PACKAGE_SECURITY PASS", before["retrogiva.exe"])

if __name__ == "__main__":
    main()
