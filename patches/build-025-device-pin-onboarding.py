#!/usr/bin/env python3
"""Build 025: re-offer Device PIN setup when no Device PIN exists."""
from pathlib import Path

path = Path("upstream/crates/rsk-display/src/lib.rs")
if not path.is_file():
    raise SystemExit(f"Build 025 patch refused: expected upstream source file not found: {path}")
source = path.read_text()
old = "let onboarding = !locked && !dcfg.pin_declined;"
new = "let onboarding = !locked;"
if source.count(old) != 1:
    raise SystemExit(
        "Build 025 patch refused: expected exactly one onboarding expression; "
        "source may have changed. No source was modified."
    )
path.write_text(source.replace(old, new, 1))
print("Build 025: Device PIN onboarding is re-enabled whenever Device PIN is absent.")
