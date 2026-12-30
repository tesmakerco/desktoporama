#!/usr/bin/env python3
"""The analysis in src/level.cpp gives what the original Python one gave, cell for cell.
golden/ holds made-up desktops at one pixel a cell and the original's answers.
usage: level.py path/to/idlescenes"""
import hashlib, json, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image

here, bad = Path(__file__).parent / "golden", 0
for want in sorted(here.glob("*.json")):
    for scene, a in json.loads(want.read_text()).items():
        with tempfile.TemporaryDirectory() as t:
            run = subprocess.run([sys.argv[1], "--plan", want.with_suffix(".png"), scene, str(a["top"]), t + "/x"], capture_output=True, text=True, check=True)
            got = json.loads(run.stdout)
            plain = Image.open(t + "/x.plain.png").convert("RGB").tobytes()
            fog = Image.open(t + "/x.fog.png").convert("RGB")
        wrong = [k for k in ("gw", "gh", "sections", "platforms") if got[k] != a[k]]
        if hashlib.sha256(plain).hexdigest() != a["plain"]: wrong.append("plain")
        if list(fog.size) != a["fogsize"] or max(abs(p - q) for p, q in zip(fog.tobytes(), bytes.fromhex(a["fog"]))) > 1: wrong.append("fog")
        print(want.stem, scene, "differs in " + ", ".join(wrong) if wrong else "same")
        bad += bool(wrong)
sys.exit(bad > 0)
