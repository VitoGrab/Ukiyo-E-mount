# Zoom protocol experiment

Base: v0.6.0, experimental branch only. Upstream reference: https://github.com/weiziqian/E-mount-protocol-RE/pull/4.

## Native control

Maintainer confirmed optical Power Zoom control from Imaging Edge Mobile on the a6000. The body menu was unavailable or behaved as digital zoom in the tested configurations. Upstream reports body-menu optical zoom under Optical zoom only; this has not been reproduced locally.

## Raw position probe

Commit 014dba6 enabled a SELP1650-inspired raw span (4094–7421) in the normal build environments. Hardware result: no visible change on the a6000 while selecting AZ focal lengths; no Wide/Tele control in Imaging Edge Mobile. No capture or EXIF test performed. Power Zoom was not declared. The raw mapping has been restored to the v0.6.0 baseline.

## Ring activity probe

Commit 35aa428 implements synthetic signed 0x05 payload byte 61 activity on accepted AZ focal changes: +24 toward tele, -24 toward wide, for eight periodic status preparations, then zero. These are experimental values within upstream observed ring-speed ranges, not measured physical movement. The signal begins with the focal change, rather than delaying the existing selector/capture path. Cold profile apply and short-session reset clear the pulse. Power Zoom capability and speed bounds remain unchanged. No new build environment or profile format is introduced. Host assertions cover direction, duration and reset; execution and firmware build remain pending.

Hardware test: use existing Arsat AZ profile, cold start, make isolated settled steps in both directions and then a slow sweep. Observe any focal-length overlay or zoom bar. Check that aperture selection remains functional. If negative, consider a longer pulse or a fully handled Power Zoom declaration before inferring that the body ignores this field. Do not advertise 0x1E support without a handler and replies.
