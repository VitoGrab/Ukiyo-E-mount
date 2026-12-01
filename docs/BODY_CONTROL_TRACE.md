# Body control trace — research branch

This branch is separate from Stage 6 release acceptance. Debug builds enable complete body-to-lens validated frame logging over USB CDC. Production flags do not enable it. No change to lens declarations, profile generation, focal mapping or protocol replies is intended.

## Capture

- Use standard Debug, with camera supply disconnected from the USB-powered MCU rail as required by the existing USB bench procedure. Retain the camera-side sense divider and common ground. Open Monitor before attaching/powering the camera.
- Use a known DZ or prime profile for initial control tests, in A or M, so the aperture dial does not alter focal length. Record body model/firmware, profile, exposure mode, and actual function assigned to each configurable button.
- Capture idle baseline (5–10 s). Send `rx mark C1-before`, press C1 once, release, wait 2 s, send `rx mark C1-after`. Repeat at least three times per function, including press/hold/release if meaningful. Repeat separately for C2, AEL, Fn, Menu, Movie, and a known aperture-dial and half-press control. Test configurable functions independently (e.g. Focus Magnifier and AEL); a physical button identity need not appear on the lens bus. Avoid combined actions initially. Movie may alter normal exposure state; distinguish a video mode transition from the button itself.
- Save the full monitor log. Run `s` before and after each batch; check BODY_RX_DROPPED and BODY_RX_USB_ERRORS deltas and normal protocol error counters. A missing event in a lossy interval is inconclusive.

## Format

`RXF sequence t_us length` introduces a checksum-validated body-to-lens frame; `RXD sequence offset HEX` carries up to 16 consecutive bytes per line, including original header, payload, checksum and terminator across all lines. Sequence numbers are monotonically incremented per accepted frame (32-bit wrap); t_us uses MCU micros (wrap about 71.6 min). Reconstruct by sequence and offset and verify length and checksum. The CMD echo provides timestamped manual markers, not direct detection of the physical button. Compare class, ID, length and payload across repeated baseline/marked windows, excluding the ordinary header sequence, checksum and known cycle-dependent fields.

The bounded ISR-to-main queue has seven usable entries; every accepted frame is offered, but USB backpressure may cause drops. No malformed frames or padding are included, and no lens-to-body traffic is captured. USB writes are bounded by available space; a partial write counts as an error. Capture is not passive electrical sniffing, and adding ISR copy work and USB output may affect timing. Verify hardware stability and repeat any suspicious result. Do not merge this diagnostic branch without separate review. Firmware build, RAM budget and hardware behavior are pending verification.
