# SELP1650 reference reconstruction — R01

Experimental branch from main 9535978. This is a reconstructed electronic reference, not a byte-exact capture replay. The normal build selects this reference unconditionally; the stored BIN is not changed or used for optics. Return to main for normal manual lenses. No physical AF, iris, OSS or zoom motor exists.

## Evidence and motivation

A borrowed Sigma 100–400 without PZ displayed focal-length changes on the a6000. This distinguishes focal-length indication from body-driven PZ. Previous isolated raw-position, ring, PZ capability and Sony ID probes did not enable the overlay or remote W/T controls. The protocol-grade probe was not hardware-qualified before changing strategy.

Sources: [PZ PR](https://github.com/weiziqian/E-mount-protocol-RE/pull/4), upstream [0x05](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x05.md), [0x06](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x06.md), [0x07](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x07.md), [0x08](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x08.md), [0x09](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x09.md). The a6000 research [lens chapter](https://github.com/RafalB82/sony-a6000-re/blob/HEAD/docs/en/07-lens.md) describes the NID_LENS_INFORMATION structure and multiple AF gates; it does not identify a PZ gate. [Remote API chapter](https://github.com/RafalB82/sony-a6000-re/blob/HEAD/docs/en/19-sony-remote-lan.md) documents actZoom v1.0, start/stop and zoomInformation; availability with this emulator is unknown. Firmware disassembly deferred.

## R01 implementation

Known 0x07/08 identity, 16–50 mm f/3.5–5.6, Sony 0x09 payload, native 0x05 AF rates and flags, native 0x06 prefix and limits, virtual zoom encoder 4094–7421 with normalized 0–16384, separate nominal/exact focal approximations, 0x1E handler and acknowledgement. Retain proven transport and supported subset of native capability mask, not full Sony mask; unknown commands are not promised. Disable forced MF runtime overrides. Synthetic focus responses and iris state are approximations, not true optical autofocus or aperture control. Unknown descriptor/optical rows/0x3D remain baseline; OSS is not implemented. Full upstream raw initialization captures are unavailable in the public material inspected.

## Test

Standard Debug build; no profile upload. Cold boot, check reported 16–50 identity, AF/MF selection, optical-only menu zoom, fresh Imaging Edge Mobile W/T, then try zoom. Capture USB monitor output, especially ZOOM_CHANGED. Do not judge image sharpness or exposure: the adapter has no physical actuator. If no controls, inspect actual initialization frames and compare against native capture before further reducing the reference. Host and firmware build not yet executed. Existing normal profile tests require adaptation because this branch intentionally overrides all profiles.

