# Zoom protocol experiment

Base: v0.6.0, experimental branch only. Upstream reference: https://github.com/weiziqian/E-mount-protocol-RE/pull/4.

## Native control

Optical Power Zoom control from Imaging Edge Mobile on the a6000 was confirmed. The body menu was unavailable or behaved as digital zoom in the tested configurations. Upstream reports body-menu optical zoom under Optical zoom only; this has not been reproduced locally.

## Raw position probe

Commit 014dba6 enabled a SELP1650-inspired raw span (4094–7421) in the normal build environments. Hardware result: no visible change on the a6000 while selecting AZ focal lengths; no Wide/Tele control in Imaging Edge Mobile. No capture or EXIF test performed. Power Zoom was not declared. The raw mapping has been restored to the v0.6.0 baseline.

## Ring activity probe

Commit 35aa428 implements synthetic signed 0x05 payload byte 61 activity on accepted AZ focal changes: +24 toward tele, -24 toward wide, for eight periodic status preparations, then zero. These are experimental values within upstream observed ring-speed ranges, not measured physical movement. The signal begins with the focal change, rather than delaying the existing selector/capture path. Cold profile apply and short-session reset clear the pulse. Power Zoom capability and speed bounds remain unchanged. No new build environment or profile format is introduced. Host assertions cover direction, duration and reset; execution and firmware build remain pending.

Hardware test: use existing Arsat AZ profile, cold start, make isolated settled steps in both directions and then a slow sweep. Observe any focal-length overlay or zoom bar. Check that aperture selection remains functional. If negative, consider a longer pulse or a fully handled Power Zoom declaration before inferring that the body ignores this field. Do not advertise 0x1E support without a handler and replies.

Hardware result: no focal-length overlay or zoom bar was observed. A capture at virtual f/9 (105 mm) showed no reported unexpected EXIF differences; the original image and extracted tags were not supplied. The synthetic ring pulse is removed from the next probe.

## Virtual Power Zoom probe — AZ only

The first PZ probe enables bit 29 in 0x01 and sets 0x07 pl[19..22] to the SELP1650 speed bounds (6060, 700) for explicit v2 AZ profiles only. Prime, DZ and legacy profiles remain unchanged. The 0x04 record 0x1E is parsed only for this feature on checksum-valid frames; a 1E 00 receipt is appended to the periodic 0x06 tail per accepted record, subject to existing frame capacity. Direction 0xffff is tele, 0 is wide, and speed zero stops. No other direction values are interpreted as absolute targets. A 250 ms command watchdog is a deliberate conservative virtual-drive behavior; no physical motor is involved. At speeds up to 700, one focal-map step occurs immediately and then every eight status frames; up to 1465, every four; above that, every frame. This cadence is experimental. All three focal pairs and both AZ position words follow the existing applied map index. An unchanged body aperture selection, including a repeated capture request, does not overwrite remote zoom; a different accepted dial selection resumes the normal AZ mapping. Concurrent continued PZ commands can still move it. Session reset stops the drive without intentionally changing the applied focal. No new build environment or BIN format. Host assertions added, execution and firmware build pending. The 0x06 receipt path and a6000 acceptance require hardware verification. DZ support is deferred until the first PZ handshake/command test is successful.

Hardware result (161ca50): no body zoom overlay and no Wide/Tele controls in Imaging Edge Mobile. The supplied log confirms short wake, settled AZ selections from 105 to 130 mm, capture request traffic and subsequent suspend. No 0x1E receipt counter or outgoing capability trace was supplied; the absence of records is not established by this log.

## Sony model-ID probe

For explicit AZ profiles only, temporarily report SELP1650 ID 0x8019 in 0x07 pl[9..10]. Keep protocol version, MF declarations, focal and aperture specifications, speed bounds and command handling unchanged. This isolates possible model-ID gating, motivated by the individual Sony ID branches documented in upstream lens_id.md for A7 IV; applicability to a6000 is unknown. A real Sony ID can activate model-specific behavior and metadata, so this is not a production identity. Use a full cold handshake and reconnect Imaging Edge Mobile. Check MF and dial operation before testing zoom. No BIN changes. Build and hardware verification pending.

Hardware result (8037fd1): forced MF and AZ selection remained functional. No zoom overlay, optical-only menu zoom or Imaging Edge Mobile W/T controls appeared. Clear Image Zoom was available for JPEG without RAW, from 1x to 2x; operating it produced no observed USB monitor reaction. This does not establish absence of 0x1E traffic because dedicated counters were not present. Model-ID override removed.

## Protocol grade probe

For explicit AZ only, temporarily report 0x0120 instead of 0x0108 in 0x07 pl[2..3]. Restore the profile's original lens ID. All other PZ declarations, MF parameters, focal mapping and transport behavior remain unchanged. The version is taken from upstream SELP1650 observations; whether this grade gates PZ on a6000 is unknown. Use a cold handshake and fresh Imaging Edge connection. Host assertions check the declared version for AZ and unchanged version elsewhere; execution and build pending.
