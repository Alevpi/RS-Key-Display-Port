#!/usr/bin/env python3
"""Build 025: re-offer mandatory Device PIN setup when no Device PIN exists.

The upstream UI remembers a prior "Continue without PIN" choice in EF_DISPLAY.
That flag must not permanently suppress the Device PIN onboarding: FIDO PIN and
Device PIN are separate credentials. This patch changes only the onboarding
decision; the upstream PIN storage, retry counters, USB/FIDO/CCID paths and
bootloader image layout remain untouched.
"""
from pathlib import Path

path = Path("crates/rsk-display/src/lib.rs")
source = path.read_text()
old = "let onboarding = !locked && !dcfg.pin_declined;"
new = "let onboarding = !locked;"
if source.count(old) != 1:
    raise SystemExit(f"Build 025 patch refused: expected one onboarding expression in {path}")
source = source.replace(old, new, 1)
path.write_text(source)
print("Build 025: Device PIN onboarding is re-enabled whenever Device PIN is absent.")
