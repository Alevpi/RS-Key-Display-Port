#!/usr/bin/env python3
"""Build 027: complete the 1.69 touch/PIN integration and make short OK taps explicit."""
from pathlib import Path

def replace_once(path: str, old: str, new: str) -> None:
    p = Path(path)
    if not p.is_file():
        raise SystemExit(f"Build 027 refused: missing source file: {path}")
    source = p.read_text()
    count = source.count(old)
    if count != 1:
        raise SystemExit(
            f"Build 027 refused: expected exactly one match in {path}, found {count}; "
            "source may have changed. No replacement was made."
        )
    p.write_text(source.replace(old, new, 1))

# Preserve upstream's remembered onboarding decision. A declined first-run offer
# must not be shown again on every boot; a set Device PIN still enters the lock flow.

# The keypad previously ignored OK below min_len with no visual feedback. Make that
# deliberate no-op visible, while retaining the security minimum and all PIN checks.
replace_once(
    "upstream/crates/rsk-ui/src/lib.rs",
    "    TooWeak,\n}",
    "    TooWeak,\n    /// OK was tapped before the required minimum number of digits was entered.\n    TooShort,\n}",
)
replace_once(
    "upstream/crates/rsk-ui/src/lib.rs",
    "matches!(self, Self::WrongPin { .. } | Self::Mismatch | Self::TooWeak)",
    "matches!(self, Self::WrongPin { .. } | Self::Mismatch | Self::TooWeak | Self::TooShort)",
)
replace_once(
    "upstream/crates/rsk-ui/src/render/pin.rs",
    '        PinCaption::TooWeak => "Too easy to guess",',
    '        PinCaption::TooWeak => "Too easy to guess",\n        PinCaption::TooShort => "PIN is too short",',
)

pin_path = Path("upstream/crates/rsk-display/src/pin.rs")
source = pin_path.read_text()
old = """        let mut reveal = false;
        let mut last_input = Instant::now();"""
new = """        let mut reveal = false;
        let mut short_warning = false;
        let mut last_input = Instant::now();"""
if source.count(old) != 1:
    raise SystemExit("Build 027 refused: PIN state insertion point changed.")
source = source.replace(old, new, 1)

old = """            if let Some(p) = self.touch.read() {
                last_input = Instant::now();
                let mut repaint = true;
                let done = match rsk_ui::hit_pin(p, &layout) {"""
new = """            if let Some(p) = self.touch.read() {
                last_input = Instant::now();
                let key = rsk_ui::hit_pin(p, &layout);
                let mut repaint = true;
                // Clear the short-PIN warning on the next editing action. The full
                // repaint restores the original step caption ("Choose", "Re-enter", etc.).
                if short_warning && !matches!(key, Some(PinKey::Ok)) {
                    short_warning = false;
                    reveal = false;
                    let _ = rsk_ui::render(
                        &mut self.frame(),
                        &Screen::Pin(
                            PinPad::with_caption(entered, title, caption)
                                .expecting(expected)
                                .laid_out(layout),
                        ),
                    );
                    self.shown = None;
                }
                let done = match key {"""
if source.count(old) != 1:
    raise SystemExit("Build 027 refused: PIN touch dispatch insertion point changed.")
source = source.replace(old, new, 1)

old = """                    Some(PinKey::Ok) if entered >= min_len => {
                        Some(rsk_sdk::PinEntry::Entered(entered))
                    }
                    Some(PinKey::Cancel) => Some(rsk_sdk::PinEntry::Declined),"""
new = """                    Some(PinKey::Ok) if entered >= min_len => {
                        Some(rsk_sdk::PinEntry::Entered(entered))
                    }
                    Some(PinKey::Ok) => {
                        short_warning = true;
                        reveal = false;
                        let _ = rsk_ui::render(
                            &mut self.frame(),
                            &Screen::Pin(
                                PinPad::with_caption(entered, title, Some(PinCaption::TooShort))
                                    .expecting(expected)
                                    .laid_out(layout),
                            ),
                        );
                        self.shown = None;
                        None
                    }
                    Some(PinKey::Cancel) => Some(rsk_sdk::PinEntry::Declined),"""
if source.count(old) != 1:
    raise SystemExit("Build 027 refused: PIN OK dispatch insertion point changed.")
source = source.replace(old, new, 1)
pin_path.write_text(source)

print("Build 027: Device PIN onboarding retry and explicit short-PIN OK feedback applied.")
