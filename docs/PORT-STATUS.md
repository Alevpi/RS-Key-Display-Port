# Trusted-display port status — RP2350-Touch-LCD-1.69

## Work branch

`feature/rs-key-trusted-display-169`

## Source baseline

The port targets the upstream RS-Key v0.5.0 source at commit
`174509cbb5cb9552eee2addaa9834b0100457573` (2026-12-02). The upstream repository
is consumed read-only; all board-specific changes belong in this repository.

## Important correction to the prototype

`src/main.c` is a Pico SDK display/touch demo, not an authenticator. Its
`pin_code` and `pin_confirmed` variables must not be used as device PIN state.
The upstream firmware already implements the trusted PIN and presence flows:

- `rsk-display` owns the PIN collection and trusted operation-confirmation flows.
- `rsk-fido` owns device-PIN verification, retry counters and CTAP clientPIN state.
- `firmware/src/presence.rs` selects `TouchPresence` for `--features display`.
- `firmware/src/display.rs` is the board-specific panel/touch adapter.

Therefore, the fix is a hardware port into the existing trusted-display backend,
not a new PIN protocol or a second PIN store.

## Verified hardware facts

For Waveshare RP2350-Touch-LCD-1.69:

- RP2350A, 16 MiB flash.
- ST7789V2, 240×280 visible pixels, SPI1 (SCLK GPIO10, MOSI GPIO11).
- LCD DC GPIO8, CS GPIO9, RESET GPIO13, backlight GPIO25.
- CST816T touch over I2C1: SDA GPIO6, SCL GPIO7, address 0x15,
  reset GPIO22, interrupt GPIO21.
- LCD GRAM Y offset: 20 pixels (the current working demo applies it).

The 1.47-B board is a separate no-touch target and must not inherit the 1.69
CST816T configuration.

## Port blockers in upstream v0.5.0

1. Upstream `rsk-ui` hard-codes `PANEL_W=240`, `PANEL_H=320`; the port needs
   a 240×280 board geometry selected at build time, with rendering and hit-tests
   sharing the same dimensions.
2. Upstream `firmware/src/display_panel.rs` is a PIO serial transport, while
   this board's proven transport is SPI1. The transport must be replaced/adapted
   while preserving `rsk_ui::scene::FrameTarget`.
3. Upstream `firmware/src/display.rs` parses CST328/CST3530 reports. This board
   uses CST816T; add a separate report reader and normalize its coordinates to
   the 240×280 UI coordinate space. Do not reuse CST328/CST3530 parsing.
4. The board profile must express the actual GPIO, flash and display settings,
   and compile-time pin collision checks must be updated for SPI1/I2C1.
5. The firmware entry point must construct the SPI1 panel and I2C1 CST816T,
   then pass them into the existing `rsk_display::Ui` and
   `TouchPresence`. Do not bypass the existing FIDO worker or PIN verifier.

## Required end-to-end behavior

- PIN set from the display uses the upstream `PinEntry`/PIN verifier path.
- PIN set or changed through the host program is reflected in the display's
  actual `device_pin_is_set` state; no cached display-only boolean.
- Correct PIN succeeds; incorrect PIN returns the upstream error and retry
  state. The display never treats tapping OK as successful authentication.
- CTAPHID cancel, keepalives, presence timeout, PIN retry/lockout and token
  invalidation remain upstream-owned.
- Approve/Deny prompts use the upstream trusted display ceremony.

## Acceptance checks

1. Host tests for CST816T press/release parsing, bounds and orientation.
2. Host tests for 240×280 geometry, clipping, PIN keypad hit regions and all
   existing `rsk-ui` tests.
3. Build the full TrustZone firmware for the 1.69 board with `display`,
   `LED_KIND=none`, 16 MiB flash; no `no-touch` feature.
4. Verify PIN setup from display, PIN setup/change from host, cold reboot state,
   correct/wrong PIN, retry counter behavior, and a real FIDO authentication.
5. Verify the 1.47-B no-touch target remains separate and unchanged.

A display-only demo build is not an integration result. A UF2 is releasable only
after the complete firmware build and the acceptance checks above.
