# RS-Key firmware integration — Waveshare 1.69

## Current hardware proof

The RP2350-Touch-LCD-1.69 hardware layer is working on the physical board:
- ST7789V2 LCD, 240×280, SPI1 (GPIO10/11), control pins GPIO8/9/13, backlight GPIO25.
- CST816T touch controller, I2C1 (GPIO6/7), address 0x15, reset GPIO22, interrupt GPIO21.

The current Pico SDK C firmware is a board bring-up and UI prototype. It is not yet the RS-Key authenticator firmware and must not be described as integrated.

## Upstream architecture found

The upstream `TheMaxMur/RS-Key` display implementation separates the trusted UI from board hardware:

- `crates/rsk-ui`: hardware-independent screen model, rendering, touch hit-testing and PIN-pad geometry.
- `crates/rsk-display`: trusted-display flow. It collects the device/FIDO PIN through `TouchPresence::collect_pin`, presents operation-specific Allow/Deny screens, and connects those decisions to the RS-Key worker.
- `firmware/src/display.rs`: ST7789 panel transport, touch driver, backlight and `rsk_display::Hooks` implementation.
- `firmware/src/presence.rs`: selects `TouchPresence` as the firmware's `rsk_sdk::UserPresence` implementation for a display build.

The integration point is therefore the firmware's `Presence`/trusted-display backend, not a standalone PIN form. PIN collection must return the upstream `rsk_sdk::PinEntry` result to the real PIN verifier; an `OK` tap must never itself authenticate a PIN.

## Hardware differences that require a port

The upstream reference board file `firmware/boards/waveshare-touch-lcd.toml` describes the 2.8-inch board:
- 240×320 panel, ST7789, PIO transport;
- CST328 (or CST3530 on the newer revision), not CST816T;
- different LCD control pins and backlight pin.

This board is different:
- 240×280 visible panel with a Y offset of 20;
- ST7789V2 over SPI1;
- CST816T over I2C1 at 0x15.

Do not reuse the upstream CST328/CST3530 register parser or its 2.8-inch panel dimensions. The working CST816T reader in `src/main.c` is the hardware-specific starting point. Touch coordinates must be normalized to the exact 240×280 coordinate system expected by the UI before hit-testing. There is also a software geometry change to make: upstream `crates/rsk-ui/src/lib.rs` currently hard-codes `PANEL_W=240` and `PANEL_H=320`, and the retained scene renderer clips to those constants. The port must introduce a board-selected panel geometry (or a 1.69-specific patch) before the full UI can be used safely; simply cropping the 320-pixel frame would clip controls and invalidate touch hit boxes.

## Port sequence

1. **Board UI polish** — finish the 1.69 keypad layout and verify touch hit boxes after the size change.
2. **Build against a pinned upstream Rust source revision in CI** — check out `TheMaxMur/RS-Key` read-only at a recorded commit, apply only this port's patch set in the CI workspace, and keep all changes in this repository. Do not copy commits back to upstream.
3. **Add a 1.69 board configuration** — RP2350A, 16 MB flash, LCD pins above, SPI1, CST816T pins above, and a 240×280 panel profile.
4. **Adapt the panel backend** — preserve the upstream `rsk_ui::scene::FrameTarget` contract while implementing the 1.69 ST7789V2 transport and Y offset. The upstream reference uses PIO for its 2.8-inch board; the 1.69 port should use its verified SPI1 transport unless a later measurement justifies another backend.
5. **Adapt touch as a separate driver** — implement a CST816T report reader that returns the upstream `rsk_ui::Point`; add host tests for press/release, coordinate bounds and orientation.
6. **Connect trusted flows** — wire the adapted panel/touch into `rsk_display::Ui` and `TouchPresence`, then make the firmware's `Presence` alias use that backend. Keep the original PIN verifier, retry counters, CTAPHID cancellation, presence timeout, and Allow/Deny ceremony logic.
7. **Build and test the complete firmware** — preserve all existing USB/FIDO/CCID applets and run upstream tests plus board-specific tests before flashing.

## Security boundary

The prototype's local `pin_code` buffer and `pin_confirmed` flag are only for visual/touch testing. They are not an authentication decision and must not be carried into the integrated firmware. The final keypad should only collect digits into the upstream PIN-entry buffer; the RS-Key verifier decides whether they are correct and updates retry state.

## Source revision inspected

Upstream repository: https://github.com/TheMaxMur/RS-Key

Relevant upstream paths:
- `crates/rsk-ui/src/lib.rs`
- `crates/rsk-ui/src/touch.rs`
- `crates/rsk-display/src/lib.rs`
- `crates/rsk-display/src/pin.rs`
- `crates/rsk-display/src/presence.rs`
- `firmware/src/display.rs`
- `firmware/src/presence.rs`
- `firmware/boards/waveshare-touch-lcd.toml`
