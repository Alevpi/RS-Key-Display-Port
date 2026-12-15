# RS-Key Display Port — Waveshare 1.69

Отдельный порт оригинальной прошивки RS-Key для Waveshare RP2350-Touch-LCD-1.69.
Оригинальный репозиторий `TheMaxMur/RS-Key` не изменяется.

## Board profile

- RP2350A, 16 MB Flash
- ST7789V2, 240×280, SPI1 GPIO10/11, 20 MHz, Y offset 20
- LCD CS/DC/RESET: GPIO9/8/13
- Backlight: GPIO25, PWM4B
- CST816T: I2C1 GPIO6/7, address 0x15, RESET GPIO22
- I2C: 100 kHz

## Trusted-display integration

The port replaces only the board-specific display transport, touch parser,
panel geometry and board profile. The firmware continues to use upstream
`rsk-display::TouchPresence`, its PIN collection path and verifier, retry
counters, operation-specific confirmation/decline flow, and CTAPHID cancellation.
The C keypad prototype is not part of the authenticator firmware.

## Reproducible source

CI checks out upstream commit `2fdc02a0ac21fa4f9b4308224bff9b779ebb2274`
read-only, applies the hardware-only overlay and the minimal CST816T build
configuration patch, then runs the upstream TrustZone build pipeline. The UI
crate's host tests run before the firmware build. No commit is sent upstream.
The build workflow is `.github/workflows/build.yml`; its UF2 is published as a
GitHub Actions artifact.

The UF2 is unsigned; secure-boot signing remains a separate production step.
A successful CI build is necessary but physical-board verification is still
required before calling the firmware production-ready.
