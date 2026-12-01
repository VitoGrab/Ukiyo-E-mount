# Stage 6 — manual zoom profiles

Status: 6A Arsat identification/capture metadata PASS on a6000; 6B custom focal length verified at 189 mm on a6000 on `feature/manual-zoom` (v0.5.1); remaining regression checks pending. Baseline: v0.5.0, commit `4ea6d53286bc0990f38eb57011043ad0ad3f1e12`. Target milestone: v0.6.0 after acceptance, not a version bump at entry. Tracking: [#5](https://github.com/VitoGrab/Ukiyo-E-mount/issues/5). Sensor-based ring measurement is separate future research ([#6](https://github.com/VitoGrab/Ukiyo-E-mount/issues/6)). Cross-body compatibility follows Stage 6.

**Research status (2026-12-01):** the 6C experimental aperture-range and independent capture-aperture series is concluded after variant 17 (6C-28). The working AZ selector and focal/position metadata are demonstrated on the a6000, but independent physical aperture metadata and the focal overlay remain unresolved. See [consolidated findings and disposition](#6c-consolidated-findings-and-disposition--2026-12-01). Experimental history remains available for reproducibility. The agreed opt-in AZ/DZ choice and generalized synthetic descriptor are implemented on the branch; the six AZ endpoint captures passed; remaining 6D regression/build evidence and the subsequent 18 mm map revision are pending. This is not a release acceptance.

## Reference hardware and scope

Sony a6000, XIAO SAMD21, the proven camera-powered prototype, and the available Arsat M 80–200 mm f/4.5. The existing catalog declares 80–200 mm, constant maximum f/4.5, minimum f/22, default 80 mm. The equipment inventory (photography/photo-inventory.json, 2026-11-08 export) confirms f/4.5–f/22, half-stop detents through f/11, then f/16 and f/22. No AF, OSS, power zoom, physical zoom control, additional hardware or changes to the power/wake mechanism are in scope. Aperture and focal length are reported metadata unless physically measured. Preserve all 16 existing prime profiles, independent USB programming and the embedded Helios fallback.

Work on a dedicated Stage 6 branch. Commit each substage independently and stop for hardware acceptance before the next behavior change.

## 6A — correct zoom identity

1. Inspect current upstream protocol documentation and captured native manual/zoom responses. Map 0x08 payload 16–19 to BCD shortest/longest focal lengths and 20–21 to endpoint maximum apertures. Keep 0x07 lens ID/firmware identity separate, 0x3F model name, and known native MF flags. Do not copy unidentified motor/OSS fields from power zoom lenses.
2. Extend catalog and binary generation/validation jointly: distinguish prime versus zoom, enforce ordered endpoints and a valid default, verify BCD, aperture endpoints, checksums, cross-frame focal consistency and rejection of malformed profiles. First use Arsat at the existing 80 mm default; do not introduce runtime control yet.
3. Preserve byte-for-byte v1 prime images. Prefer reuse of the existing packet layout where safe; if explicit mode metadata requires a new format, design a versioned, integrity-protected extension and keep v1 prime loading and upload supported. Decide the precise representation before coding; do not repurpose unprotected reserved bytes as configuration. Ensure Flash geometry, readback, USB chunking and size checks match the selected format.
4. Test generated packets offline and program Arsat through the normal USB workflow. On a6000 confirm successful native MF, Peaking/Magnifier, shooting, model name, zoom range in available EXIF/MakerNotes, and current focal length 80 mm. Record actual tags, including LensModel, LensInfo/LensSpec, FocalLength, FNumber, FocusMode; distinguish unavailable tags from wrong values. If the body does not expose a range, validate the transmitted descriptor before changing unknown flags.

Gate 6A: valid zoom identification and shooting at 80 mm, with unchanged prime behavior. Capture ARW/JPG evidence and exact firmware commit/profile checksum.

## 6B — default focal length

- Add explicit fixed/default behavior for a zoom profile (name proposed: `zoom_default`). Retain the catalog default (Arsat 80 mm) unless the user chooses otherwise.
- Allow selection of any integer focal length inside the range during profile preparation/upload (optional prompt; Enter uses catalog default). Generate an independent temporary/custom BIN without overwriting the distributed catalog or requiring a firmware rebuild. Verify the stored profile by readback.
- Maintain one coherent current-focal state; apply to 0x05 payload 24–27 and 0x28/0x35 payload 4–7. The two values are nominal/actual candidates, not the declared zoom range; report equal chosen values provisionally until evidence establishes a reason to differ. Leave 0x05 effective focal field and unknown 0x06 zoom fields alone unless justified by capture evidence.
- Keep full zoom descriptor 80–200 in 0x08 regardless of default. Preserve independent normal aperture control and fixed-aperture prime behavior. Current focal persists across power loss because it is part of the uploaded profile.
- Validate minimum, middle (135 mm), maximum, arbitrary in-range value and rejected out-of-range inputs. On a6000 shoot at 80/135/200 mm with at least two body aperture settings; compare EXIF, MF and unchanged zoom name/range. Test sleep/wake and full power cycle.

Gate 6B: default focal selectable without recompiling; correct focal length across status/capture replies, aperture independent, persistent profile retained. This is the fallback even if aperture-focal control is unsuitable.

## 6C — aperture-focal control (experimental, opt-in)

Goal: use the body aperture dial as a virtual focal-length selector without additional electronics. Keep `zoom_default` available and unaffected. Do not enable this mode for primes.

### Separate physical optics, selector and capture metadata

- Preserve physical lens specifications independently of the selector: Arsat 80–200 mm, constant maximum f/4.5, physical minimum f/22. Keep the existing JSON schema and real aperture range. Compute virtual selector bounds in the preparation/generation tools rather than replacing physical aperture values in the catalog.
- Explore a deliberately wider virtual aperture range than the physical lens offers, using the actual limits and step positions accepted by a6000. Start by testing candidate f/1.0–f/64 limits and investigate sub-f/1.0 (e.g. f/0.85, negative photographic AV) only after confirming the wire encoding and body support, then narrow to the reliably usable range if necessary; these are experimental bounds, not confirmed body support. Identify which 0x08 and 0x05 fields control the selectable range versus lens nameplate aperture metadata. Keep these consistent where required by the body, and verify whether physical nameplate fields can remain intact.
- Select practical focal increments (prefer 5 mm where the number of distinct stable selector positions permits, otherwise 10 mm or a documented coarser mapping). Both endpoints must be reachable. Do not invent additional positions or make the mapping depend on a linear f-number scale. For Arsat, 80–200 mm needs 25 positions at 5 mm or 13 at 10 mm. Avoid redundant adjacent selector values where possible; verify all displayed positions and both dial directions.
- Maintain a separate capture aperture reference, initially the physical maximum aperture at the selected focal length (f/4.5 throughout Arsat's range). This is a nominal reference, not a measurement of the mechanical iris. A future calibrated aperture input can replace it.

### Protocol investigation and implementation

1. Evidence first: add bounded diagnostic capture of validated 0x03 aperture pair (payload 3–4, 5–6 and selector bit in 7), and capture-time 0x1B. Current firmware already samples 0x03's second value. On a6000 in M/A, test displayed aperture steps across the virtual range, half-press, full press, metering changes, sleep/wake, and P/S auto-exposure. Establish which values represent stable dial selection versus automatic iris drive. 0x1B is a capture-time command, not a reliable live dial event.
2. Map stable, validated dial selections monotonically to focal length. Derive the table from actual discrete AV positions. Preserve the stored default until a valid deliberate selection; reject out-of-range/transient values. Maintain a single coherent focal snapshot for 0x05 and 0x28/0x35 and freeze the capture value across a shot. Keep the 0x08 rated focal range unchanged.
3. Investigate independent capture aperture reporting. Determine whether replying with the nominal physical aperture in 0x1B, and any required consistent 0x05 status during capture, results in the desired EXIF FNumber without moving/resetting the body's selector or corrupting metering or release sequencing. Do not repurpose the known 0x28/0x35 aperture-offset fields. The body may record the commanded exposure aperture regardless of the lens response; separate capture EXIF is a hypothesis, not a guaranteed capability. Trace requests and responses and inspect ARW/JPG metadata, including LensInfo/LensSpec, FNumber, MaxApertureValue, FocalLength and available MakerNotes. Test repeated shots without dial movement, aperture-focal changes, half-press/full press, exposure consistency and selector restoration. Do not claim that the reported maximum aperture is the actual shooting aperture when the physical ring is stopped down.
4. If independent capture aperture reporting is not achievable without adverse effects, test an explicit focal-selection/lock gesture via the aperture dial followed by normal aperture reporting, or retain a documented opt-in selector mode with its metadata limitation. Gesture, entry/exit feedback and mode semantics require separate design approval. Never silently overload prime aperture behavior. Prefer M/A; if automatic modes cannot be identified reliably on the wire, do not claim firmware can distinguish them.
5. Persist only the selected profile mode/default; changing focal length during shooting must not continuously write Flash. Hold selected focal length over short sleep/wake; on full reboot use the stored default until a valid selection. Keep sensor-driven modes outside Stage 6.

Gate 6C: repeatable selection throughout the focal range with practical 5 or 10 mm increments where supported; correct captured focal metadata; no accidental changes on shutter/auto exposure in supported operation; predictable wake/reset and no regression of 6B. Independently verify whether nominal physical maximum aperture can be reported at capture without exposure, selector or release regressions. If that experiment fails, document the limitation and agree on fallback before shipping. If dynamic selection itself fails, retain default mode as the supported implementation.

## 6D — extended regression and release

| Test | Coverage |
|---|---|
| Python profile and upload tests | All 16 primes plus four zoom catalog entries; valid/invalid images, mode/default bounds, picker, detached confirmation, USB write/readback and interrupted/invalid transfer behavior |
| Native C tests | v1 prime compatibility, zoom validation, focal packet updates, CRC/checksums, malformed ranges, mode isolation and capture consistency |
| Builds | Debug and Production; verify generated artifacts and Flash region limits |
| Arsat hardware | Full range, default and aperture-focal modes, independent aperture in default mode, EXIF, MF, sleep/wake, off/on and profile replacement |
| Other lenses | Test other physically available lenses; include prime switching (Helios/Hanimex/Jupiter-9 as available), fixed aperture and additional zoom profiles as available; distinguish catalog/offline checks from camera or optical checks |
| Maintenance and autonomy | USB-only profile programming with camera detached; readback, unplug USB before body mount; flash retention, repeated body-only wake/remount; production LEDs off |

Do not change other catalog lenses' optical specifications without evidence. Verify all four zoom descriptors offline (Arsat, CZJ Vario-Sonnar, Vivitar Series 1, Asahi SMC Takumar); do not claim physical validation of untested lenses. Update release asset packaging to include all supported zoom BINs (not prime-only filter). Record exact firmware version, commit, profile ID/default/mode, camera, file names and ExifTool values. Publish v0.6.0 only after agreed acceptance. Stage 7 is systematic testing of a6500 and additional bodies.

## Sources

- [E-mount 0x08 descriptor](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x08.md)
- [0x05 status](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x05.md)
- [0x28 capture](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x28.md), [0x35](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x35.md)
- [0x03 body aperture commands](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x03.md), [0x1B capture aperture](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x1B.md)
- [Existing profile format](LENS_PROFILES.md), [Flash programming](PROFILE_FLASH.md).

## 6A implementation notes (v0.5.1)

The v1 559-byte layout already carries both BCD focal endpoints and both nameplate maximum apertures. Constant-aperture zooms now use these existing fields, with equal default focal values in status and capture templates. The four catalog zooms are generated and selectable; variable-aperture zooms are deliberately rejected at this stage. No runtime focal selection, USB default prompt or virtual aperture range is introduced. Prime binaries are unchanged. Arsat at 80 mm passed the identification and capture-metadata test below. Remaining hardware and host/build regression checks are not yet documented.

### 6A hardware evidence — Arsat, Sony a6000

Three successful captures were reported using the v0.5.1 Stage 6A test workflow (source reference `794f2d0e435f7c3faae5a4b62c4e4a3b9463befa`, catalog profile `arsat-m-80-200-4-5`, default 80 mm; generated catalog payload CRC32 `858E9FCD`). The following values are transcribed from the supplied ExifTool output, not independently extracted from the original JPEG files.

| JPEG | FNumber | MaxApertureValue | FocalLength | MinFocalLength | MaxFocalLength | LensZoomPosition | FocusMode |
|---|---:|---:|---:|---:|---:|---:|---|
| DSC04869.JPG | 22.0 | 4.5 | 80 mm | 80 mm | 200 mm | 0% | Manual |
| DSC04870.JPG | 8.0 | 4.5 | 80 mm | 80 mm | 200 mm | 0% | Manual |
| DSC04871.JPG | 4.5 | 4.5 | 80 mm | 80 mm | 200 mm | 0% | Manual |

All three: LensModel and composite LensID = ARSAT M 80-200mm f4.5; LensInfo = 80-200mm f/4.5; LensSpec = E 80-200mm F4.5; SonyMaxApertureValue = 4.5; FocalLengthIn35mmFormat = 120 mm; LensFormat = Full-frame; LensMount = E-mount; no AF points used. Generic/unknown Sony lens type and LensMount2 are unchanged in this evidence and are not failures of the model/range reporting. Aperture and focal length are reported settings, not optical measurements. The output confirms successful still captures, correct zoom identification, default focal length and independent reported aperture at three values. Peaking/Magnifier, prime regression, explicit power/wake checks, complete host tests and Production build are not separately confirmed by these excerpts.

6B follow-up: check LensZoomPosition at intermediate/tele defaults (135/200 mm) before changing any unknown zoom-related fields. The observed 0% at 80 mm does not establish how the body derives the percentage.

### 6B implementation — default focal length at profile upload

The existing Stage 6A firmware already validates a stored focal length anywhere inside the zoom range and loads the complete v1 image at initialization. The interactive uploader now returns a selected catalog record and, for zooms only, prompts for an integer focal length in mm (Enter = catalog default, q = cancel). It builds the personalized image in memory with the existing generator before opening USB CDC. Catalog JSON, checked-in BINs and firmware remain unchanged. Prime selection has no additional prompt. The existing detached confirmation and byte-for-byte Flash readback are retained. `PROFILE_FOCAL_LENGTH_MM` reports the nominal focal length encoded in the verified image, including when reading `--info`. No new mode metadata is necessary for the fixed/default behavior and no firmware rebuild is required on a board already running Stage 6A v0.5.1. Test Arsat at 80, 135, 175 and 200 mm; record LensZoomPosition, LensInfo/LensSpec, FocalLength, FNumber, and power-cycle persistence. Aperture-focal control remains deferred to 6C.

### 6B hardware evidence — custom focal length 189 mm

Successful interactive selection of 189 mm was confirmed by supplied ExifTool output for DSC04872.JPG after the Stage 6B host-tool change (source reference `c3eece8e1cad0f3bf1643c89fb5f9ef0a933db67`). The output reports FocalLength = 189 mm in both ExifIFD and Sony MakerNotes; MinFocalLength = 80 mm, MaxFocalLength = 200 mm; LensInfo = 80-200mm f/4.5; LensSpec = E 80-200mm F4.5; LensModel and composite LensID = ARSAT M 80-200mm f4.5; FNumber = 4.5, MaxApertureValue and SonyMaxApertureValue = 4.5; 35 mm equivalent = 283 mm; FocusMode = Manual. LensZoomPosition remains 0% (both Sony entries), as it did at 80 mm in 6A.

PASS for custom-focal reporting with unchanged rated range and lens identity. LensZoomPosition is not derived solely from the reported focal length and endpoints in this configuration; a separate position field in 0x06 is a candidate, not an established mapping. Leave unknown fields unchanged and defer investigation of that ancillary MakerNote unless needed for body behavior. Additional endpoint, independent aperture at the custom focal, power-cycle/sleep-wake, prime regression and host/build tests remain to be recorded. No original JPEG was independently inspected. Stage 6C remains the next development task; no firmware changes are made by this evidence update.

### 6C-1 — aperture observation (experimental)

The existing `arsat-m-80-200-4-5` remains the default zoom (`zoom_range`). A second catalog record `arsat-m-80-200-4-5-aperture` (`zoom_aperture`) retains the real optical values, but its generated v1 BIN advertises a consistent virtual f/1–f/64 range, including the 0x08 nameplate fields, and starts at f/1 and 80 mm. The nameplate aperture is deliberately virtual in this experiment; do not interpret it as physical optics. The picker labels both modes. The experimental profile has no custom focal prompt yet. The v1 BIN contains no independent mode flag or physical aperture metadata; introduce integrity-protected persistent mode metadata before enabling runtime selection. Other zooms retain default mode pending this test. The eventual catalog will offer both modes for each zoom.

With the body-to-XIAO 3V3 power connection physically isolated, retain shared ground and a body-side A0 sense divider so USB cannot drive LOGIC_VCC. Do not hot-connect USB to a directly body-powered 3V3 rail. Program with the camera detached, then reset/re-arm using the isolated wiring. Confirm the A0 reading follows the body before driving the bus.

Use the USB monitor at 115200. `A03 t=<ms> a=<hex> b=<hex> s=<hex> live=<hex>` records changes in payload[3..4], [5..6] and [7] of validated 0x03 frames. `live` is the candidate selected by bit 7 (not a verified exposure-dial value). `A1B t=<ms> raw=<hex>` records each validated 0x1B request, including repeats. Decode f = 2^((raw - 4096)/512). The ISR stores bounded events only; USB writes occur outside it. `s` status exposes `APERTURE_EVENTS_DROPPED`; a nonzero count means the record is incomplete. For evidence, start with an open monitor and a fresh reset. Record displayed dial steps in M/A, both directions, half-press, full press, and P/S separately. No dynamic focal mapping, reply changes beyond the experimental profile, or capture-aperture override in this commit. Production debug consolidation (`UKIYO_DEBUG`) is separate and must preserve the USB profile programming path.

### 6C-1 hardware evidence and extended range probe

Test logs on a6000 in M mode with the original f/1–64 `[AZ]` profile confirm live dial changes without a deliberate half-press, both 0x03 aperture fields equal after initialization, and 0x1B matching the selected aperture at capture (f/4, 8, 11, 16, 32, 64). Intermediate ramp values typically change by 0x20 at 40 ms intervals. The stable grid uses 0x00/0x55/0xAA fractional bytes. The 0x03 flags changed from 0x1C to 0x18 during half/full press and returned to 0x1C; this is body-specific evidence, not a universal shutter flag. Three short wakes succeeded, with zero dropped aperture events, zero UART errors and zero dropped requests. BAD_FRAMES increased from 4 to 23; RX_SKIPPED_BYTES saturated at 65535. The final direct full-press test at f/11 reached 0x1700 at 1603463 ms, then 0x18 at 1604204 ms and 0x1B at 1604378 ms. Other exposure modes remain untested.

Replace only the existing Arsat `[AZ]` BIN with a new experimental range, raw 0x0F00–0x1E00 (f/0.70710678–128), starting at 0x0F00. The 0x05 descriptor endpoints are 0x00 and 0x78; the 0x08 BCD nameplate bytes are experimental 0x07 at both ends. The v1 loader accepts this exact combination for zooms, while retaining normal validation for all other profiles and compatibility with the previous probe. Neither endpoint is confirmed on a6000. A zero descriptor may be interpreted specially by a body; if the handshake or aperture control fails, isolate lower/upper endpoint tests separately. No dynamic focal mapping, focal range change, or EXIF aperture override. Retain the [DZ]/[AZ] lens names. Use M, 1/3 EV, sweep both directions slowly and record actual display endpoints plus 0x03/0x1B and counter deltas. Test capture at each accessible extreme. The theoretical maximum is 46 positions. Standard 20–300 mm and an extended telephoto scale remain candidates; defer Sigma 21–35 and Takumar 135–600 edge-case profiles until mapping design, including focal validation beyond 500 mm and variable-aperture Sigma support. Do not imply ownership or hardware testing of those lenses.

### 6C-2 preparation — approved maps and constrained selector profiles (2026-11-28)

Extended Arsat [AZ] probe advertised 0x0F00–0x1E00; the a6000 displayed f/1–90, but accepted 0x0FAB and 0x1E00 in both 0x03 and 0x1B, with captures at each. 0x0F00 was not reached. The hidden high-end values 0x1D55 and 0x1DAA were also observed. Baseline APERTURE_EVENTS_DROPPED=4512 remained unchanged during the measured sweep; camera USB had been connected to inspect EXIF and the sleep timeout had been changed to one minute. Cause of baseline drops is not established. Delta: RX_FRAMES +4632, BAD_FRAMES +7, UART_ERRORS/REQUEST_DROPPED/FAILED_SESSIONS +0. Use the visible f/1–90 grid only (40 positions).

The two fixed [focal maps](FOCAL_LENGTH_MAPS.md), standard 20–210 mm and telephoto 35–600 mm, were approved. Rename catalog sources to `fixed`, `default_zoom`, `aperture_zoom`, with explicit `focal_length_map` on AZ. All four existing default zoom names end in [DZ]. Arsat [AZ] now advertises only the map subrange 0x14AA–0x1CAA and remains fixed at 80 mm. Add two clearly marked selectable [TEST] [AZ] edge-case records, Sigma 21–35 and SMC Takumar 135–600; the latter extends zoom focal validation to 600 mm. Existing 16 primes and Arsat [DZ] BIN remain byte-identical; the other three DZ images change their model strings/checksums only. Prior probes remain loadable for diagnostic compatibility. This step does not change runtime focal reporting, shutter behavior, wake, power, USB monitoring, or the v1 binary header. The next implementation must explicitly encode mode/map in integrity-protected profile data before enabling dynamic updates, then test 0x05 and capture focal snapshots. Record actual displayed selector endpoints and confirm no out-of-range dial positions on camera for all three AZ profiles. User-facing focal maps are fixed; do not change assignments without explicit design approval.

### 6C-2 constrained selector hardware acceptance (2026-11-28)

Source firmware/catalog commit `34d12ec09297adc800feb4a012ed3958fcf5cf49`, v0.5.1, Sony a6000. ExifTool excerpts were supplied for eight JPEG captures; the original images were not independently inspected. Each of the three AZ records was tested at both ends of its available selector range.

| File | Profile | FNumber | FocalLength (EXIF and Sony) | Min–MaxFocalLength (Sony) | LensSpec | Result |
|---|---|---:|---:|---|---|---|
| DSC04884.JPG | Helios 44M-4 | 3.5 | 58 mm | 58 mm (prime) | E 58mm F2 | Prime capture regression pass |
| DSC04885.JPG | Arsat [DZ], custom 180 mm | 4.5 | 180 mm | 80–200 mm | E 80-200mm F4.5 | DZ capture regression pass |
| DSC04886.JPG | Arsat [AZ], lower selector endpoint | 5 | 80 mm | 80–200 mm | E 80-200mm F5 | Pass |
| DSC04887.JPG | Arsat [AZ], upper selector endpoint | 81 | 80 mm | 80–200 mm | E 80-200mm F5 | Pass |
| DSC04888.JPG | Sigma [TEST] [AZ], lower selector endpoint | 1.1 | 21 mm | 21–35 mm | E 21-35mm F1.1 | Pass |
| DSC04889.JPG | Sigma [TEST] [AZ], upper selector endpoint | 2 | 21 mm | 21–35 mm | E 21-35mm F1.1 | Pass |
| DSC04890.JPG | Takumar [TEST] [AZ], lower selector endpoint | 5 | 135 mm | 135–600 mm | E 135-600mm F5 | Pass |
| DSC04891.JPG | Takumar [TEST] [AZ], upper selector endpoint | 90 | 135 mm | 135–600 mm | E 135-600mm F5 | Pass |

All eight excerpts report Manual Focus and no AF points used. All zoom records report LensZoomPosition = 0%. LensModel and composite LensID match the programmed identity, including [DZ], [AZ] and [TEST] markers. Both ExifIFD FocalLength and Sony FocalLength match the programmed default/custom value; AZ does not yet dynamically change focal length. Sony MaxFocalLength = 600 mm confirms that the extended descriptor is accepted and recorded, not yet that a live or capture focal length of 600 mm is accepted. The AZ virtual maximum aperture is reflected in LensSpec, LensInfo, ExifIFD MaxApertureValue and SonyMaxApertureValue. Capture FNumber reflects the selected virtual aperture. Physical aperture metadata is therefore unresolved; do not claim it is independent of the selector. These are protocol/metadata tests, not optical tests of the Sigma or Takumar lenses.

Acceptance: constrained AZ endpoint captures, profile identity, declared focal range, prime capture and custom DZ capture passed on this body. Full host-suite and Debug/Production build results, a complete sweep of every mapped position, focus-aid regression, power/wake regression and other body/exposure-mode validation were not supplied with these excerpts.

Next: introduce explicit integrity-protected AZ mode/map metadata without altering existing prime/DZ behavior, then implement settled 0x03 selector decoding independent of the lossy USB diagnostic queue. Keep the existing capture aperture semantics unchanged for this experiment. Update current focal fields in 0x05, 0x28 and 0x35 coherently, and test endpoint, intermediate and rapid-dial captures, wake restoration and a direct shutter release before assuming dynamic focal reporting works. Treat the display of focal length on the camera as a separate experimental observation.

### 6C-3 dynamic focal-length reporting — first implementation

A temporary focal-length indication was observed during zoom movement on a native Sony E-mount Sigma 100–400 mm and a populated LensZoomPosition EXIF field. Third-party status alone does not exclude the on-screen indication. Upstream reverse engineering identifies 0x05 focal-length fields and a possible 0x06 position-based movement detector on other bodies; neither is proven to control the a6000 overlay in this implementation.

Scope: update only the duplicated focal-length pairs in 0x05 (frame offsets 30/32), 0x28 and 0x35 (offsets 10/12), in mm × 10. Do not change 0x06, optical rows, focus, aperture replies, lens identity, capability flags, sleep/wake or GPIO timing. Capture aperture/virtual LensSpec remain unchanged. Test the body display and both EXIF focal fields, LensZoomPosition, focus mode and range.

New AZ images use schema v2, 559 bytes, with map tag 1 (standard) or 2 (telephoto) at offset 12 and CRC32 over bytes 12–558. The tag and map-constrained aperture/focal endpoints must agree. V1 images, including old AZ probes, remain loadable but never activate dynamic selection. Prime/DZ images and the embedded fallback remain byte-identical v1.

The validated receive ISR observes 0x03 with equal targets and flags 0x1C/0x18, on the exact in-range 1/3 EV grid; repeated samples must span at least 200 ms, with no gap over 100 ms. Initialization states, ramps, unequal targets and invalid values reset the candidate. The first a6000 M experiment also accepts an exact in-range 0x1B release target immediately, so a quick release need not wait for the dwell. Automatic exposure modes are not validated and may drive iris values without a user selection; test M with 1/3 EV only. A single-byte mailbox publishes the accepted index to main context. Only main context modifies TX buffers; normal transmit code repairs frame checksums. Apply before status 0x05 or requested 0x28/0x35 replies. Short wake clears the pending dwell, preserving the accepted focal; cold profile application restores its default. No dependency on USB connection, queue or logging.

Status fields AZ_MAP (0/1/2), AZ_FOCAL_MM, AZ_RAW and AZ_CHANGES expose the current applied state. ZOOM_CHANGED reports applied focal updates best-effort over CDC. Changes may be coalesced in diagnostics if USB cannot keep up. No additional packet is transmitted unsolicited. If the body overlay remains absent, investigate 0x06 zoom position separately and compare LensZoomPosition metadata against the native Sigma. Do not assume it is solely determined by the third-party lens classification.

Hardware test: build/upload Debug, upload a new v2 AZ profile, reset with safe isolated-sense wiring. Record initial status, then slow dial steps, rapid sweep with settling, direct shutter release, short sleep/wake, and both endpoint/intermediate JPEGs. Arsat f/5 -> 80 mm, f/18 -> 135 mm, f/81 -> 200 mm; Sigma f/1.1 -> 21 mm, f/1.4 -> 25 mm, f/2 -> 35 mm; Takumar f/5 -> 135 mm, f/20 -> 280 mm, f/90 -> 600 mm. Repeat Helios and Arsat DZ for regression. Do not claim overlay, dynamic EXIF, 600 mm capture or wake behavior verified until hardware evidence is available.

Offline verification: an isolated copy of the new C selector core was compiled with cc -std=c99 -Wall -Wextra -Werror and AddressSanitizer/UndefinedBehaviorSanitizer using stub packet arrays and the canonical maps. It accepted exactly the 40 intended RAW codes across the full u16 domain, passed every selector position in each of the three profile ranges, and passed invalid/init/ramp/gap/dwell, immediate release, timer-wrap, repeated-value and disabled-mode cases. This is a core test, not a complete firmware build or native repository suite. Git tree inspection confirms that only the three AZ BINs changed; all 20 v1 fixed/DZ BINs are unchanged. Full integration tests and hardware acceptance remain pending.

### 6C-3 hardware evidence: dynamic AZ focal reporting

Reported Sony a6000 JPEG metadata from v0.5.1 commit `25016c2ab83693b0db9e6831c88ee5393974c4c3`. Original JPEG files were not independently inspected.

| File | Arsat AZ selector | EXIF and Sony focal | 35 mm equivalent | LensZoomPosition |
|---|---:|---:|---:|---:|
| DSC04892.JPG | f/5 | 80 mm | 120 mm | 0% |
| DSC04893.JPG | f/81 | 200 mm | 300 mm | 0% |
| DSC04894.JPG | f/8 | 100 mm | 150 mm | 0% |
| DSC04895.JPG | f/16 | 130 mm | 195 mm | 0% |

All four preserve the rated 80–200 mm range, ARSAT M 80-200mm f4.5 [AZ] model, MF and no AF points used. Dynamic capture focal reporting is confirmed for these four positions. Virtual aperture remains visible in FNumber and nameplate metadata. No transient focal-length overlay appeared on the body; LensZoomPosition remained 0%. Live status delivery and direct-release timing have not been independently isolated by these EXIF excerpts. The overlay is the priority; the MakerNote percentage is optional. The working AZ milestone is designated v0.5.2; full Stage 6 acceptance is still open.

### 6C-4 first 0x06 position experiment (v0.5.2)

Upstream [0x06 analysis](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x06.md) suggests two position fields; actual a6000 overlay and MakerNote sources are not established. After the MF override, explicit v2 AZ only replaces payload[4..5] and [11..12] (frame offsets 10..11, 17..18). Position B is round((applied_focal - min_focal) * 16384 / (max_focal - min_focal)); position A = B + 4096. Both are unsigned little-endian. At wide/mid/tele the synthetic positions span 0x0000–0x4000. These are normalized focal positions, not measured mechanical encoders. The experiment does not modify 0x05 flags, 0x08 capabilities, lens ID, focus behavior or packet tails. Existing AZ v2 images are unchanged; v1, including DZ and primes, retains the previous 0x06 baseline. The new AZ_ZOOM_POSITION status field reports B. Test the same four Arsat positions and observe the body without shutter release, then inspect capture EXIF. If no overlay appears, investigate the 0x05 pl[95] and 0x08 capability fields separately. A positive overlay alone is sufficient for this experiment; a changed percentage is optional. Build identity is 0.5.2, protocol 1.08; no release tag or main merge in this step.

### 6C-4 hardware evidence and follow-up hypotheses

Sony a6000, v0.5.2, commit `85b610c767c0a40dffe7ce2b9e5c6a23894c3dad`. Supplied ExifTool output (original JPEGs not independently inspected):

| File | Selector | FocalLength (EXIF/Sony) | LensZoomPosition (both Sony entries) |
|---|---:|---:|---:|
| DSC04896.JPG | f/5 | 80 mm | 0% |
| DSC04897.JPG | f/10 | 110 mm | 25% |
| DSC04898.JPG | f/81 | 200 mm | 100% |

All three preserve MF, the 80–200 mm range and the [AZ] identity. The paired 0x06 position experiment establishes a causal link to the recorded zoom percentage, consistent with the normalized position B / 16384. It does not isolate which of the two fields is consumed. No focal-length overlay was observed. On a native Sony E PZ 18–105mm F4 G OSS, the overlay remained visible during simultaneous changes of zoom and aperture; a simple conflict between the two controls is therefore not supported.

Retain the working position reporting. Overlay investigation remains separate. Reassessment of upstream documentation: 0x05 pl[95] is an aperture-related value, not a proven zoom flag. Prefer an isolated test of 0x06 pl[6] bit 4 (position valid), currently cleared by the MF override; then consider 0x05 pl[22] bit 6 (lens motion, not proven zoom-specific), and the init descriptor/capability differences. 0x08 has 23 prime-versus-zoom/OSS candidate bytes from a three-lens comparison, not independently identified zoom flags. 0x07 lens ID zero is outside both the Sony E and third-party ID ranges in the analyzed A7 IV firmware; its effect on a6000 overlay is unknown. Avoid spoofing a production lens ID or copying an entire AF/OSS descriptor. See upstream [0x06](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x06.md), [0x05](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x05.md), [0x08](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x08.md), [lens ID](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/lens_id.md). Findings from newer bodies are hypotheses for a6000. No protocol change in this documentation commit.

### 6C-5 combined status experiment (v0.5.2)

Three related status changes are tested together, for explicit v2 AZ only: 0x06 pl[6] bit 4 set (position valid); 0x05 pl[22] bit 6 set for 16 emitted periodic status frames after each accepted focal change, then cleared; 0x06 pl[23] bit 6 toggles at a validated 0x03 cycle boundary (pl[11]=0, N=pl[10]>=2), or every second boundary for N=1. The cycle phase is kept independently of the TX buffer so the MF override no longer destroys it in AZ. Cold apply and short-session reset clear the motion pulse and cycle phase; focal selection is otherwise unchanged. The 16-frame pulse is an experimental duration, not a measured native zoom timing. Other status bits, focus mode, AZ positions, capture aperture, descriptors, lens IDs and all BINs remain unchanged. Prime/DZ behavior is untouched. If the body overlay appears, retain the combination and run prime regression; otherwise proceed to selected 0x08 capability fields. A positive result does not isolate which of the three bits is necessary.

Separate future experiment: temporary Arsat AZ identity using the Sony FE 70–200 mm F4 G OSS ID, followed by a nonzero ID with no known assigned model. Verify exact IDs and classification before testing; an unlisted ID is not proof of an unassigned value. Compare body overlay, firmware-version MakerNotes (issue #3), MF, model identification and focal/aperture metadata. Known Sony ID spoofing may invoke lens-specific corrections and capabilities; do not make it a production default. Keep this test separate from status and descriptor experiments.

### 6C-5 hardware result

No visible change in the focal-length overlay was observed after the combined status experiment (commit `5c550a5c6a59e109d9dd9fa1d512b60de7326e6d`). Retain the three changes for now; they did not solve the overlay. Native Sony E PZ 18–105mm F4 G OSS reports LensSpecFeatures = E PZ G OSS, while Sigma 100–400mm F5–6.3 DG DN OS | C reports E only and still displays the overlay. PZ identification is therefore not necessary for this behavior.

### 6C-6 native descriptor completion experiment (v0.5.2)

The current 0x08 template already contains the first six documented native runs (0x28–0x53) and matches nine of the ten previously identified candidate offsets against the published native fill pattern. Exact zoom-specific values remain unresolved: upstream does not publish a complete multi-zoom bytewise capture comparison. Add the eight missing documented native runs from [0x08 analysis](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x08.md), 29 payload bytes in total, and set bits 2/3 in pl[13] (0xE1 -> 0xED; keep the existing full-frame and status-length negotiation bits). These are combined experimental changes, not proven zoom or OSS capability flags. The ranges and data are:

| Payload start | Bytes (hex) |
|---|---|
| 0x5F | 01 01 01 09 09 |
| 0x69 | E6 80 DD 52 |
| 0x6E | D0 DD DF F0 |
| 0x73 | 08 A0 DD E0 |
| 0x85 | 84 64 27 |
| 0x89 | 06 10 FF 33 |
| 0x9F | 0C 0C |
| 0xB0 | 07 07 FF |

Apply after cold profile loading, only for explicit AZ, with checksum refreshed. Preserve nameplate, selector limits, focus-source nibble, pl[85], lens ID, aperture-ring declaration and all BIN files. Retain 6C-5 status changes. No PZ, AF or OSS feature is intentionally enabled; the unknown descriptor bytes may have other effects. Test handshake, MF, overlay without capture, focal and zoom percentage in EXIF, and sleep/wake. If the experiment fails, isolate/revert the descriptor probe as appropriate before the separate Lens ID experiment. A positive outcome would require subsequent isolation of the responsible byte(s). No new release tag or version bump.

### 6C-6 hardware result

No body overlay change was observed with commit `852fa656ea8c799c48912fe277fafd2737a38bb8`. The experimental descriptor completion and pl[13] changes are removed from the next build; the established 6C-5 status behavior is retained. No additional EXIF excerpts were supplied for this test.

### 6C-7 distinct live focal fields (v0.5.2)

The native E PZ 18–105mm F4 G OSS overlay was observed to display whole millimetres and update in 1 mm increments even during small zoom movements. This does not establish which field the overlay reads. Upstream [0x05 analysis](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x05.md#focal-length) shows different values in pl[24..25] and pl[26..27] on Sony zooms, while the emulator has sent equal values. Test only the first live focal word: for explicit AZ it is nominal +2 RAW units (+0.2 mm) except at the long endpoint, where it is nominal -2 RAW units. The second word remains exactly nominal; the first stays inside the declared range. These offsets are synthetic, not calibrated optical values. Apply at cold profile load and on accepted focal changes. The nominal diagnostic getter reads the second word. Both capture focal words in 0x28/0x35 remain nominal, position reporting and flags remain unchanged, and v1 Prime/DZ are unaffected. All BINs remain unchanged. The experiment tests whether unequal live focal fields influence the body overlay, not whether the first word has a particular optical interpretation. If negative, test staged motion timing separately before Lens ID. A USB logic analyzer is available for later passive captures; actual model, input tolerance, sampling rate and a safe inline connection must be verified before use. Available native zooms for capture include SELP1650 and SELP18105G; the Sigma 100–400 was borrowed and is not currently available.

### 6C-7 hardware result

The distinct live focal words did not activate the body overlay at any tested selector position (commit `dc93684776c4d7c099c6f29bd950837acd0bfe40`). Restore equal focal words. Passive native-lens captures are deferred until the physical adapter is complete and the Meike rings are available for inline connection; the existing prototype has intermittent board retention/contact problems. Do not dismantle it for this experiment.

### 6C-8 staged live zoom motion (v0.5.2)

Retain the approved 200 ms settled-selector filter and immediate exact capture focal in 0x28/0x35. After accepting a new target, the first two periodic status cycles assert motion while retaining the previous live position and focal. Over the next 12 cycles, integer smoothstep interpolates from the current live focal to the accepted target (acceleration then deceleration), with 0x06 position leading 0x05 focal by one cycle. The final cycle brings both to the exact target; the existing 16-cycle motion pulse then clears. No wire frame order change. A new accepted target restarts from the current live focal. Release 0x1B and capture 0x28/0x35 snap live state to the accepted target; the capture focal remains exact, but the body's cached position percentage during an immediate release needs hardware verification. Short-session reset completes the accepted target and clears motion/phase; no Flash write. Prime/DZ unchanged. All BINs unchanged. Build switch UKIYO_AZ_TIMING_PROBE=0 restores immediate live reporting for independent ID tests. Timing constants are synthetic, not derived from a native zoom sweep. Test without shutter first, then fast release, EXIF and wake. If negative, park the timing experiment and compare Lens IDs separately.

### 6C-9 independent Lens ID experiment (v0.5.2)

Three explicit Debug build environments share the immediate-reporting baseline (UKIYO_AZ_TIMING_PROBE=0) and the 6C-5 status flags. No descriptor probe or synthetic focal mismatch. `seeed_xiao_az_id_zero` uses the stored zero ID; `seeed_xiao_az_id_sony` overrides 0x07 pl[9..10] with 0x802A (32810, Sony FE 70-200mm F4 G OSS, first generation; [ExifTool Sony.pm](https://github.com/exiftool/exiftool/blob/master/lib/Image/ExifTool/Sony.pm)); `seeed_xiao_az_id_unknown` uses 0x8FFE (36862, not found in that table, not proven unassigned). The override is runtime-only and AZ-only, before cold init; recompute the normal 0x07 checksum. All BINs, lens name, rated optics, protocol version and MF settings remain unchanged. Ordinary Debug/Production builds use timing and no ID override. 0x04 pl[7] is body-to-lens and is observed, not set. Status s adds WIRE_LENS_ID, BODY_04_PL7 (UNSEEN until received), AZ_TIMING_PROBE and AZ_LIVE_FOCAL_RAW (tenths of mm). Cold init and short wake reset the 0x04 observation. Test normal timing first; then explicitly select one ID environment at a time and compare against the zero-ID control. On each ID test check MF, focus aids, overlay, LensType2, LensSpecFeatures, LensModel, both focal fields, LensZoomPosition and firmware-version MakerNotes. Known Sony ID may activate model-specific correction/behavior: diagnostic only, never a release default. Use a cold session after firmware upload. If neither timing nor ID works, defer overlay until a passive native-lens capture is mechanically feasible. Restore ordinary build before normal use.

### 6C-8/9 hardware results and rollback (2026-11-29)

All four final tests were negative for the focal overlay: staged motion, immediate zero-ID control, Sony 0x802A, and unlisted 0x8FFE. Supplied JPEG EXIF excerpts (original files not independently inspected):

| File | ID | FNumber | FocalLength (both fields) | LensZoomPosition | LensType2 |
|---|---|---:|---:|---:|---|
| DSC04903.JPG | 0x0000 | 8 | 100 mm | 17% | Unknown E-mount lens or other lens |
| DSC04904.JPG | 0x802A | 9 | 105 mm | 21% | Sony FE 70-200mm F4 G OSS |
| DSC04905.JPG | 0x8FFE | 10 | 110 mm | 25% | Unknown (36862) |

All retain MF, Arsat LensModel, 80–200 mm and LensSpecFeatures=E. The known Sony ID changes Composite LensID, so it is unsuitable as the normal identity. No firmware-version tag or BODY_04_PL7 values were supplied; those questions remain open. Occasional blue flashes during selector adjustment were observed. The RX LED signals handshake completion (100 ms); TX signals increases in bad frames, dropped requests, unknown records or UART errors (300 ms). The LED identity and counter deltas are unknown. No conclusion about a missing protocol command can be drawn from this alone.

Restore every non-documentation file to commit `85b610c767c0a40dffe7ce2b9e5c6a23894c3dad` (v0.5.2), keeping the development history and all supplied evidence. All later experiment descriptions above are historical, not active behavior. The active baseline retains immediate dynamic focal reporting and 0x06 zoom percentage; the status flag/cycle experiment, descriptor probes, focal mismatch, timing ramp, diagnostic ID overrides, associated diagnostics and test environments are removed. All 23 BINs are unchanged. Hardware overlay investigation is deferred to [issue #7](https://github.com/VitoGrab/Ukiyo-E-mount/issues/7) until the physical adapter is complete and Meike rings can provide a passive inline capture connection. Avoid further speculative changes and dismantling the current prototype. The rollback is verified by matching non-documentation Git blob IDs, not a fresh build or camera test. Full regression remains pending.

### 6C-10 capture aperture scenario 1 (v0.5.2)

Following the rollback of the overlay experiments, probe separation of the AZ selector from capture aperture. Existing 0x05 current aperture and 0x1B reply already carry the virtual wide-open aperture while the body records the selected virtual f-number. Newer upstream documentation ([0x28](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x28.md), [0x35](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x35.md)) describes pl[9..10] as an optional aperture value, whereas the earlier a7C II analysis treated it as an offset. The effect on recorded FNumber is unverified. Test this field only. For explicit AZ, latch the body 0x08 request pl[1] bit 7 (clear permits, set prohibits); default to prohibited, preserve across short wake, reset on cold profile apply. Immediately before each capture reply, populate pl[9..10] with the virtual maximum aperture from 0x08 reply pl[0..1] only when permitted; otherwise zero. Arsat = 0x14AA (display f/5). 0x05, 0x1B, selector ranges, focal and zoom reporting, Prime/DZ and all BIN files remain unchanged. The diagnostic status fields AZ_CAPTURE_APERTURE_ALLOWED and AZ_CAPTURE_APERTURE_REPORTS distinguish negotiation from actual preparation of a nonzero capture reply. No claim of successful delivery or EXIF override is implied by the counter. Test in M at f/5, f/8, f/16, f/81 and compare FNumber, MaxApertureValue, FocalLength and LensZoomPosition; check exposure completion, metering and wake. If FNumber remains selected despite nonzero replies, the field alone does not override it on a6000. Do not volunteer the field to a body that disallows it, due to documented metering regressions on a9 II. Scenario 2 (physical maximum f/4.5 outside the virtual range) is deferred until scenario 1 hardware results. No physical aperture measurement or new profile format is implied.

### 6C-10 hardware result (scenario 1)

Sony a6000 / Arsat AZ, v0.5.2, commit `4e6249c80c271c2bca947e7097098b0b99534351`: negative. Supplied log confirms AZ_CAPTURE_APERTURE_ALLOWED=1 and AZ_CAPTURE_APERTURE_REPORTS=2 after one exposure. DSC04906.JPG reports FNumber=f/9, MaxApertureValue=f/5, FocalLength=105 mm (both EXIF and Sony), LensZoomPosition=21%, MF and the original AZ identity. The capture reply was prepared with virtual f/5, but the recorded FNumber remained the selected virtual f/9. The counter alone does not establish body-side consumption of the field. Live ZOOM_CHANGED events before shutter release independently confirm dynamic 0x03 selection. Between the two RUNNING status snapshots, BAD_FRAMES rose from 1 to 15, UART_ERRORS and REQUEST_DROPPED stayed zero. The initial FAULT had no UART or CS/VD activity and a later cold session succeeded. The capture trace includes 0x1B raw=0x1655 and 0x35 requests. The timing/counter evidence does not isolate a cause for the bad frames or earlier LED flashes. Shutdown subsequently reached SUSPENDED_AFTER_0x16_TX_LOW; wake was not demonstrated in this excerpt. Original JPEG was not independently inspected.

### 6C-11 capture aperture scenario 2 (v0.5.2)

Keep exactly the negotiated capture-field mechanism from scenario 1. Change only the Arsat AZ capture aperture to the physical wide-open f/4.5, encoded as 0x1455 (1/3 EV grid index 13), below the virtual f/5 limit 0x14AA. Match the exact Arsat AZ model name and virtual maximum; no general physical-aperture field exists in v2. Other AZ profiles retain scenario 1; Prime/DZ unchanged. Do not modify 0x05, 0x1B, descriptors, selector range, capture focal, zoom position, or BINs. This is a temporary out-of-range probe, not a production model or a claim to measure the actual manual iris. Test in M at f/9 (105 mm) for direct comparison and at one other selector position; check FNumber, MaxApertureValue, focal and zoom, report counter, BAD_FRAMES and exposure completion. If negative, restore the known baseline rather than accumulate unsupported aperture fields. No scenario 3 is authorized in this change.

### 6C-11 hardware result and rollback (2026-11-29)

Scenario 2, commit `51145ff4154ec40ce454c035bcee41118033c07b`, was negative on the Sony a6000 with Arsat AZ. Negotiation remained allowed after short wake and two nonzero capture replies were prepared following one exposure. The intended out-of-range capture aperture was f/4.5 (0x1455); DSC04907.JPG still reports FNumber=f/9, MaxApertureValue=f/5, FocalLength=105 mm (both EXIF and Sony), LensZoomPosition=21%, and MF. Supplied EXIF excerpts were not independently extracted; counters establish preparation of replies, not camera-side interpretation of their payload. Both scenarios therefore failed to override recorded FNumber on this body. The result does not establish behavior on other bodies or exclude other protocol mechanisms.

Additional evidence: one successful short wake (WAKE_SUCCESS_COUNT=1, retries=0, cold reinits=0), followed by live selector changes 105→110→105 mm and successful exposure. AZ_CAPTURE_APERTURE_ALLOWED=1 persisted across short wake. BAD_FRAMES rose from 0 to 8 between status snapshots; UART_ERRORS=0, REQUEST_DROPPED=0, FAILED_SESSIONS=0. The preexisting frozen trace and cumulative counters do not localize the malformed frames. Final shutdown entered SUSPENDED_AFTER_0x16_TX_LOW.

Both capture-aperture probes are removed by restoring all non-documentation files to `7d93ab811d65cba003837f64576cfbd46023ef44`, retaining the experimental commits and evidence. No further speculative aperture override is planned at this stage. Known AZ limitation: FNumber follows the virtual aperture selector, not the physical iris setting. MaxApertureValue and LensInfo also reflect the declared virtual range. Preserve the actual manual aperture separately when needed; do not interpret these tags as measured optical values. DZ and prime behavior remain unchanged. Further investigation, if warranted, should use body-specific evidence. The rollback is verified by matching Git blob IDs, not by a fresh build or hardware regression.

### 6C-12 variable maximum aperture descriptor probe (v0.5.2)

After the two unsuccessful capture-aperture overrides and rollback, investigate how a variable-aperture zoom reports its current maximum. The generator presently discards physical wide/tele aperture values for AZ and duplicates virtual maximum in 0x08 nameplate; changing the catalog alone cannot test this. Keep all BINs and 0x08 unchanged. For the exact Arsat AZ identity, Standard map, 80–200 mm and virtual bounds 0x14AA–0x1CAA only, update live 0x05 pl[44], pl[46], pl[51] together as the accepted focal changes, including cold default. The pl[46] meaning is unknown; keep it equal to the other maximum fields as in the baseline. Synthetic maximum decreases in f-number from f/5 at 80 mm to f/2 at 200 mm, linearly in AV, quantized to the nearest 1/3 EV (one step per 15 mm). Anchors: 80/f5, 110/f4, 140/f3.2, 170/f2.5, 200/f2. The narrow limit pl[52] and all other status and capture fields, including current aperture, remain unchanged. No change to AZ accepted index limits: newly selectable values below f/5, if any, do not map to an Arsat focal. The intentionally inconsistent live maximum vs init limit may be ignored or cause body clamping, metering or selection changes; stop if operation becomes unstable. Prime, DZ and other AZ unchanged. Status s exposes AZ_VARIABLE_MAX_PROBE and AZ_MAX_DESCRIPTOR. Test in M: advance to 110/140/170/200 mm, check lowest accessible f-number and EXIF FNumber/MaxApertureValue/SonyMaxApertureValue/LensSpec; reverse and verify recovery. Use slow settled changes and cold restart if the selector becomes trapped below f/5. Do not treat synthetic apertures as physical values. No other hypothesis combined with this probe. Hardware result pending.

### 6C-12 hardware result

Negative on a6000 / Arsat AZ. At 200 mm, status confirms AZ_VARIABLE_MAX_PROBE=1 and AZ_MAX_DESCRIPTOR=0x18 (f/2); no selector expansion was observed. DSC04908.JPG: FNumber=f/81, MaxApertureValue and SonyMaxApertureValue=f/5, LensSpec=E 80-200mm F5, both focal values=200 mm, LensZoomPosition=100%, MF. Live selector sweeps work. BAD_FRAMES increased from 7 to 16 between snapshots, UART_ERRORS and REQUEST_DROPPED stayed zero; no cause isolated. Native SELP1650 reference JPEGs DSC04910 (50 mm) and DSC04911 (16 mm) show MaxApertureValue 5.6 and 3.5, SonyMaxApertureValue 5.8 and 3.7, respectively, with invariant LensSpec/LensInfo 16–50 f/3.5–5.6 and zoom position 100/0%. Both contain LensE-mountVersion 1.20, LensFirmwareVersion Ver.01.009. The body changes its available aperture range shortly after the native focal overlay appears. This temporal correlation suggests a shared zoom-state mechanism, but does not prove one. EXIF excerpts and observations supplied; originals not independently inspected.

### 6C-13 variable-aperture declaration (v0.5.2)

Arsat AZ only. At cold profile apply override rated endpoint bytes 0x08 pl[20]=0x10 (wide f/1), pl[21]=0x50 (tele f/5). Set low 12 bits of pl[25..26] (b12_IrisZmFNoShiftMax) to 0x04AA, the absolute difference between grid AV values 0x14AA and 0x1000, corresponding to 14 thirds of an EV. This encoding is a hypothesis inferred from the AV scale, not measured on a native lens; preserve the upper nibble and manual iris flags. Refresh 0x08 checksum. Align the previous 0x05 live descriptor curve to f/1 at 80 mm and f/5 at 200 mm, linear in AV and quantized to thirds. Keep 0x08 pl[0..3] declared f/5–81 and internal selector range unchanged to distinguish endpoint declaration from simply lowering the initial range. Thus the wide-end nameplate/descriptor intentionally conflicts with the static selector maximum. Values below f/5 are ignored by AZ. Do not change BINs, current aperture fields, or capture metadata. Check range immediately after cold handshake at default wide and after settled zoom movement; compare EXIF and status AZ_IRIS_SHIFT_MAX. If range expands, test reversed endpoint direction separately. Do not assume that a successful endpoint declaration identifies the dynamic mechanism.

Deferred separate hypothesis: [lens aperture control](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/lens_aperture_control.md) identifies mechanical/manual iris declaration in 0x08 pl[24] and absolute manual aperture plus validity in 0x05 pl[17..19]. To preserve the body dial as AZ selector, normal live operation must remain Auto (validity bit clear); only a bounded exposure interval may assert Manual with the desired aperture and then restore Auto. Freeze accepted focal during this interval, avoid feeding manual-induced 0x03 values back into AZ, and ensure restoration on capture completion, timeout, shutdown or wake. The correct trigger must be determined from body chronology: 0x1B may be too late, and half-press alone is not proof of exposure. A7 IV parsing evidence does not establish a6000 support or successful EXIF override. No manual aperture switching implemented in 6C-13.

### 6C-13 hardware result and 6C-14 isolation matrix (2026-11-29)

Partial positive: the a6000 permits f/1 at the 80 mm / f/5 selector position, but the lower f-number limit returns immediately to f/5 at other focal positions. The focal overlay remains absent. This disproves the overlay being a necessary condition for the observed aperture range change, but does not identify which field is responsible. The initial bound, endpoint declaration and live descriptor are deliberately inconsistent; no conclusion about the encoding or focal breakpoint role of b12_IrisZmFNoShiftMax is established. No EXIF or new serial status was supplied for this test.

Compile-time variants (same Arsat AZ BIN, no other profile changes):

| Variant | Environment | 0x08 wide/tele | Shift | 0x05 descriptor |
|---|---|---|---|---|
| 0 | seeed_xiao (reference) | f/1 / f/5 | 0x4AA | f/1 -> f/5 |
| 1 (A) | seeed_xiao_az_iris_a | f/5 / f/1 | 0x4AA | f/5 -> f/1 |
| 2 (B) | seeed_xiao_az_iris_b | f/1 / f/5 | 0 | f/1 -> f/5 |
| 3 (C) | seeed_xiao_az_iris_c | f/1 / f/5 | 0x4AA | constant f/5 |

Each test requires a cold session. Observe lowest selectable f-number at 80, 85, 110, 140, 195, 200 mm and after returning to wide. Values below f/5 remain outside the Arsat AZ selector map; to reach 200 mm from an expanded range, select f/81, then test whether the lower limit persists as focal selection changes. Do not interpret scrolling the same dial through intermediate positions as a fixed-focal limit measurement. Record any clamping or automatic selector change, focal overlay, status variant/descriptor/shift, and representative EXIF. Distinguish a persistent wide-end range from initialization-only behavior by returning to 80 mm without restarting. Test A reverses both endpoint declaration and live curve; B and C each change only one component relative to reference. No manual aperture switching yet. Keep experimental firmware out of a production release pending results.

### 6C-14 hardware results — 2026-12-01

Sony a6000, Arsat AZ, v0.5.2, isolation builds from `36a1e75854a112f3ed626c78752a35c82c294ea2`.

| Variant | 0x08 wide/tele | Iris shift | 0x05 maximum descriptor | Observed aperture range expansion |
|---|---|---|---|---|
| 0 | f/1–5 | 0x4AA | Dynamic f/1 to f/5 | Wide end (80 mm) only |
| A | f/5–1 | 0x4AA | Dynamic f/5 to f/1 | None observed |
| B | f/1–5 | 0x000 | Dynamic f/1 to f/5 | Wide end (80 mm) only |
| C | f/1–5 | 0x4AA | Constant f/5 | Wide end (80 mm) only |

In variant 0, the body aperture indication remained f/5 at the wide-end boundary while the selector jumped to f/1. Intermediate values between f/1 and f/5 could not be traversed independently: dial movement changed the accepted focal length and the lower limit returned to f/5. The supplied 0x03 sweep contains settled live values 0x14AA–0x1CAA and intermediate drive values. Final status confirmed variant 0, 80 mm, AZ_RAW=0x14AA, AZ_MAX_DESCRIPTOR=0x08, AZ_IRIS_SHIFT_MAX=0x4AA, AZ_CHANGES=30 and one successful short wake. APERTURE_EVENTS_DROPPED=2259, BAD_FRAMES=34, UART_ERRORS=0 and REQUEST_DROPPED=0.

Variant A completed sweeps in both directions, including 80 and 200 mm, with no observed expansion at either end. Final status confirmed variant 1, 200 mm, AZ_RAW=0x1CAA, AZ_MAX_DESCRIPTOR=0x08 and AZ_IRIS_SHIFT_MAX=0x4AA. APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=2, UART_ERRORS=0 and REQUEST_DROPPED=0. Following 0x16, confirmed LOGIC_VCC loss returned the emulator to ARMED; this is not evidence of a successful protocol wake. The negative result does not establish a general body limitation against reverse aperture curves.

Variant B retained wide-end expansion despite AZ_IRIS_SHIFT_MAX=0. Status confirmed variant 2, 80 mm, AZ_RAW=0x14AA, AZ_MAX_DESCRIPTOR=0x08 and AZ_ZOOM_POSITION=0. A sweep reached 200 mm and returned to 80 mm. A supplied exposure log shows live 0x03=0x14AA before and after the capture sequence (0x35 and 0x19); no corresponding 0x1B event is present in the excerpt. APERTURE_EVENTS_DROPPED remained at 1452 across the later status snapshots, including the exposure; BAD_FRAMES increased from 11 to 27 over the observed interval, UART_ERRORS and REQUEST_DROPPED remained zero. Final state was SUSPENDED after acknowledged 0x16.

Variant B EXIF excerpt:

| Field | Value |
|---|---|
| FNumber / MaxApertureValue | f/1 / f/1 |
| SonyMaxApertureValue | f/5 |
| LensSpec / LensInfo | E 80-200mm F1-5 / 80-200mm f/1-5 |
| LensModel | ARSAT M 80-200mm f4.5 [AZ] |
| FocalLength (EXIF and Sony) | 80 mm |
| LensZoomPosition | 0% |
| FocusMode | Manual |

The recorded f/1 differs from the accepted AZ selector raw value and observed live aperture drive of f/5. This demonstrates that these values need not agree; the exact body-side calculation and capture protocol path remain unknown. No physical iris measurement is implied. The original image was not independently inspected.

Variant C retained expansion only at 80 mm. Two status snapshots confirm variant 3, 80 mm, AZ_RAW=0x14AA, AZ_ZOOM_POSITION=0, AZ_MAX_DESCRIPTOR=0x2D (constant f/5), and AZ_IRIS_SHIFT_MAX=0x4AA. The later sweep reached 200 mm, returned to 80 mm, and included transitions between 80 and 85 mm. One successful short wake was recorded, with zero retries and cold reinits. AZ_CHANGES increased from 9 to 17. APERTURE_EVENTS_DROPPED remained at 4566 between snapshots; BAD_FRAMES increased from 19 to 30, UART_ERRORS and REQUEST_DROPPED remained zero, and FAILED_SESSIONS=0.

| Field | DSC04913.JPG | DSC04914.JPG |
|---|---|---|
| FocalLength (EXIF and Sony) | 80 mm | 85 mm |
| LensZoomPosition | 0% | 4% |
| FNumber | f/1 | f/5.6 |
| MaxApertureValue | f/1 | f/5 |
| SonyMaxApertureValue | f/5 | f/5 |
| LensSpec / LensInfo | E 80-200mm F1-5 / 80-200mm f/1-5 | Same |
| LensE-mountVersion | 1.08 | 1.08 |
| LensFirmwareVersion | Ver.05.002 | Ver.05.002 |
| FocusMode | Manual | Manual |

Both images retain the original Arsat AZ LensModel and unknown Sony lens ID. The supplied 80 mm capture sequence contains live 0x03=0x14AA before and after exposure and no observed 0x1B. At 85 mm, two capture sequences contain live 0x03=0x1500 and A1B raw=0x1500. No new diagnostic drops were counted between the status snapshots; absence of a logged 0x1B at 80 mm does not independently prove absence on the wire. The large earlier loss count limits conclusions about earlier events. EXIF and serial excerpts were supplied; the original JPEGs were not independently inspected. The discontinuity between 0% and 4% zoom position despite constant 0x05 maximum descriptor strengthens the endpoint-state hypothesis, but does not yet isolate focal length from zoom position. The version tags are also positive evidence relevant to issue #3; no general cross-profile/body acceptance is implied.

### 6C-14 interpretation and next hypothesis

Neither a nonzero iris shift field nor a changing live maximum descriptor is individually necessary for the observed wide-end expansion. These tests do not establish that both can be removed simultaneously without changing the result. The rated wide/tele aperture declaration in 0x08 pl[20..21], potentially combined with focal or zoom-position information, is the leading candidate. Variant A changes two factors relative to variant 0 and cannot isolate the endpoint direction alone.

A possible next controlled experiment is to hold the 0x05 maximum descriptor at f/5 and the iris shift at zero, compare variable and equal 0x08 endpoint declarations while leaving the selector mapping unchanged, and then vary reported zoom position independently of focal length if the declaration-only comparison reproduces the effect. Each condition should be isolated from unrelated protocol changes. Capture EXIF and 0x03/0x1B evidence at settled positions, distinguish displayed/recorded aperture from actual drive values, and record diagnostic loss counters. No production acceptance is implied by these results.

### 6C-15 combined isolation probe (v0.5.2)

Variant 4 (D) combines the B and C conditions: 0x08 rated endpoints f/1–5, iris shift zero, and all three existing 0x05 maximum descriptor bytes fixed at f/5 (0x2D) throughout the Arsat AZ sweep. The existing 0x08 selector range f/5–81, current aperture, focal mapping, 0x06 zoom position and capture fields remain unchanged. Other profiles and all BIN files are unchanged.

Use the standard Debug environment `seeed_xiao` for the current experiment. The three dedicated A/B/C PlatformIO environments are retired from the active configuration; their source and build definitions remain available in commit `36a1e75854a112f3ed626c78752a35c82c294ea2`, and the host test continues to exercise variants 0–4. The Production environment is unchanged from the preceding revision and is not the environment for this test. No production qualification is implied.

After a cold start with the existing Arsat AZ profile, verify AZ_IRIS_PROBE_VARIANT=4, AZ_IRIS_SHIFT_MAX=0x0 and AZ_MAX_DESCRIPTOR=0x2D. Observe the selector at 80 mm, 85 mm and 200 mm, then return to 80 mm. Capture representative JPEGs at 80 and 85 mm, with 0x03/0x1B and status evidence. If wide-end expansion persists, neither the dynamic descriptor nor nonzero shift is required in combination under these conditions. If it disappears, the interaction between the two cannot be excluded. Do not change the zoom-position field in this test. A separate position-isolation test can follow the result.

The new host assertions cover the combined variant and the existing sweep; build and hardware results are pending.

### 6C-15 hardware result — 2026-12-01

Combined isolation variant 4 (`11e527dfc3bb9d9a90db70b6d062ff18ef8e3701`) reproduced wide-end expansion only at 80 mm. Both status snapshots confirm variant 4, AZ_MAX_DESCRIPTOR=0x2D and AZ_IRIS_SHIFT_MAX=0. Following successful cold initialization, live 0x03=0x1000 with equal fields and flags 0x1C was observed at t=25786 ms. The raw drive then rose in increments, predominantly 0x20, to 0x14AA at t=27127 ms. This establishes that sub-f/5 aperture drive values can occur during initialization, not that they are independent dial positions. AZ continued to use its original f/5–81 mapping. A sweep reached 200 mm and returned to 80 mm, followed by changes between 80 and 85 mm.

Two exposure sequences at 80 mm show 0x03 live=0x14AA without a logged 0x1B; the 85 mm exposure shows live=0x1500 and A1B raw=0x1500. No new EXIF excerpt was supplied. Final running status: AZ_CHANGES=15, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=7, UART_ERRORS=0, REQUEST_DROPPED=0. The first attempt was FAULT with detected LOGIC_VCC but no UART bytes, CS or VD edges; after a supply transition/rearm a cold handshake succeeded. No cause of the initial fault was isolated. No short wake was exercised in this log.

The dynamic maximum descriptor and nonzero iris shift are not jointly required for the observed expansion. The rated endpoint declaration and reported zoom state remain candidates. A position-isolation experiment is selected next to separate focal and position effects; an equal-endpoint control remains available as a separate subsequent experiment.

### 6C-16 fixed wide-end zoom position probe (v0.5.2)

Variant 5 retains variant 4 aperture declarations and selector behavior exactly. For the existing Arsat AZ probe only, report a fixed wide-end zoom position in both linked 0x06 fields: payload[4..5]=0x1000 and payload[11..12]=0x0000. AZ_ZOOM_POSITION reports the transmitted position (zero throughout this experiment). Actual accepted focal and the 0x05, 0x28 and 0x35 focal fields continue to follow the selector. No changes to the selector bounds, 0x08 rated endpoints f/1–5, zero shift, constant f/5 maximum descriptors, capture aperture or profile BINs. The deliberately inconsistent focal/position combination is diagnostic only; the EXIF zoom-position tag may no longer correspond to focal length. Prime, DZ, other AZ profiles and the preceding Production configuration remain unchanged.

Build standard Debug (`seeed_xiao`) and use the same stored Arsat AZ profile. After a cold session, test settled 80, 85, 110, 140 and 200 mm, then return to 80 mm. At each position, record the actual accepted focal, AZ_ZOOM_POSITION=0, and whether the aperture selector or maximum aperture changes. Compare representative JPEG FNumber, MaxApertureValue, SonyMaxApertureValue, focal length and LensZoomPosition; observe capture 0x1B and diagnostic loss. If f/1 expansion follows the fixed reported wide position at non-wide focal lengths, the position-field pair is implicated. If the expansion remains restricted to 80 mm, the pair alone is insufficient and focal/endpoint state or another field may contribute. If behavior changes more broadly, record clamping and restore the preceding working probe rather than interpret the inconsistent state as valid production behavior.

Host assertions cover the full Arsat sweep and other AZ profiles with variant 5; compilation and hardware verification are pending.

### 6C-16 hardware result — 2026-12-01

Variant 5 (`5d186f11a31985eafb6c17b634d7294a0d2ae1ec`) did not extend the wider aperture range to 85 mm. The three supplied JPEG EXIF excerpts show:

| Field | DSC04921.JPG | DSC04922.JPG | DSC04923.JPG |
|---|---|---|---|
| FocalLength (EXIF and Sony) | 80 mm | 85 mm | 80 mm |
| LensZoomPosition | 0% | 0% | 0% |
| FNumber | f/1 | f/5.6 | f/1 |
| MaxApertureValue | f/1 | f/5 | f/1 |
| SonyMaxApertureValue | f/5 | f/5 | f/5 |
| LensSpec / LensInfo | E 80-200mm F1-5 / 80-200mm f/1-5 | Same | Same |
| FocusMode | Manual | Manual |

The original Arsat AZ model name and unknown Sony lens ID were retained. At the initial 80 mm position, the body displayed f/1. At 85 mm the range narrowed; after returning to 80 mm the range expanded again but one on-screen indication remained at f/5. The final image nevertheless records FNumber=f/1. A cold-start live drive ramp again ran from 0x1000 to 0x14AA (t=33119–34441 ms). The two 80 mm exposures contained live 0x03=0x14AA and no observed 0x1B; the 85 mm exposure contained live 0x03=0x1500 and A1B raw=0x1500. Final status confirms variant 5, AZ_ZOOM_POSITION=0, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_CHANGES=2, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=5, UART_ERRORS=0, REQUEST_DROPPED=0 and FAILED_SESSIONS=1. A cold session succeeded; no short wake was exercised. The original JPEGs were not independently inspected.

The fixed 0x06 position was reflected in EXIF even at 85 mm, but was insufficient to reproduce wide-end aperture expansion at that focal length. This separates the zoom-position pair from the aperture-range decision under the tested conditions; it does not exclude interactions with other fields. A comparison of current focal against rated minimum focal is a leading hypothesis.

### 6C-17 rated wide focal endpoint probe (v0.5.2)

Variant 6 returns to the variant 4 reference (normal dynamic 0x06 position, zero iris shift, constant f/5 descriptors, rated f/1–5). Change only the rated shortest focal length in 0x08 pl[16..17] from 80 to 75 mm, BCD bytes 00 75, after the exact Arsat AZ profile has been identified and before the checksum is refreshed. Rated longest focal remains 200 mm. The accepted map and all current/capture focal fields remain 80–200 mm; every selectable focal is therefore inside the synthetic rated range, but no selectable focal equals the rated wide endpoint. The 0x06 normalized position continues to use the original map endpoints, not the synthetic nameplate. No BIN, other profile, selector range, capture aperture or Production configuration changes.

Use standard Debug (`seeed_xiao`), cold start, and the same stored Arsat AZ profile. Confirm AZ_IRIS_PROBE_VARIANT=6 and take representative images at 80 and 85 mm, then return to 80 mm. Compare body display/range, FNumber, MaxApertureValue, SonyMaxApertureValue, MinFocalLength, LensSpec, current focal, zoom position and 0x1B. The EXIF nameplate is intentionally inaccurate for this probe. If the expansion disappears while the 80 mm map position is unchanged, the rated focal endpoint is implicated. If the expansion persists, exact equality with the rated minimum is not necessary in this setup. Neither outcome proves the body's exact comparison algorithm; a separate endpoint-migration test could distinguish equality from threshold behavior. No release use of the synthetic nameplate.

Host assertions cover the changed endpoint bytes, checksum, unchanged focal sweep and other AZ profiles. Compilation and hardware verification are pending.

### Additional body UI observation

A photograph of the a6000 display from an earlier wide-end expansion build shows A mode, F1.0 in the main bottom exposure readout and a different marker near f/5 on the lower-right graphical aperture scale. The exact commit of the photographed session is not established. The same selector behavior was observed in A and M; A is preferred for subsequent manual dial tests. The photograph corroborates separate UI representations, but the source of the graphical marker and the internal body calculation are not independently established.

### 6C-17 hardware result

Variant 6 (`15b0471bf33fe5a007afa7edf77f4326131ba8c8`) eliminated the observed wide-end aperture expansion at the 80 mm selector position. Status confirms AZ_IRIS_PROBE_VARIANT=6, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_FOCAL_MM=80 and AZ_RAW=0x14AA before and after the sweep. The supplied 0x03 changes show normal selection across 80, 85, 90, 95 and 100 mm, then return to 80 mm. Final AZ_CHANGES=7, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=6 (initially 0), UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1 and FAILED_SESSIONS=1. The successful session remained running. No capture, EXIF or short wake evidence was supplied; the observation is sufficient for the UI outcome but does not independently confirm the nameplate in the body metadata. The 75 mm rated minimum is established by the tested firmware definition. The rated minimum focal field is implicated; exact equality, threshold behavior and additional body logic are not yet distinguished.

### 6C-18 migrate the rated focal endpoint match (v0.5.2)

Variant 7 retains variant 6, including the 75–200 mm synthetic nameplate, f/1–5 rated apertures, zero iris shift, constant f/5 descriptors, normal AZ mapping and normalized position. Change only the focal words in 0x05, 0x28 and 0x35 when the accepted selector raw is 0x1500 (normal 85 mm map step): transmit 75 mm instead of 85 mm. The first step remains 80 mm, the third remains 90 mm, and all other focal values are unchanged. The second step's 0x06 position remains that of 85 mm (approximately 4%); AZ_FOCAL_MM and ZOOM_CHANGED FOCAL report the wire focal, while AZ_RAW identifies the selected map step. All transmitted focal values stay within the rated range. This intentionally nonmonotonic diagnostic mapping is not a production feature. No change to stored BINs, Production or other profiles.

Use standard Debug (`seeed_xiao`), cold start, and the same Arsat AZ profile. In A or M, step slowly through raw 0x14AA, 0x1500 and 0x1555, then reverse, allowing settled updates. Observe whether aperture expansion appears at the middle step instead of the first, and record AZ_RAW, AZ_FOCAL_MM, AZ_ZOOM_POSITION and the UI behavior. If the second step becomes unstable or auto-clamps, record the resulting raw sequence instead of forcing the dial. No image is required to assess UI expansion; EXIF is optional for verifying the synthetic focal and nameplate. Migration to the second step would support the current-focal/rated-endpoint relationship independently of the first map position; it would not by itself distinguish exact equality from a nearby threshold. If negative, investigate the remaining state interaction without assuming a specific comparison algorithm.

Host assertions cover the full sweep, including the 75 mm wire value at the second step, unchanged position and other AZ profiles. Compilation and hardware verification are pending.

### 6C-18 hardware result

Variant 7 (`1651f23a7a7f2d1940a435d559fdf75c2cb8bf29`) reproduced aperture expansion exclusively at the second selector position (f/5.6, raw 0x1500), which reports 75 mm rather than its normal 85 mm. The first step (80 mm) and third step (90 mm) did not expand. The supplied log records the sequence 75 → 90 → 75 → 80 → 75 mm. Final status confirms AZ_IRIS_PROBE_VARIANT=7, AZ_FOCAL_MM=75, AZ_RAW=0x1500, AZ_ZOOM_POSITION=0x2AB (approximately 4.17%), AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_CHANGES=5, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=14, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1 and FAILED_SESSIONS=0. No captures, EXIF or short wake were supplied.

The expansion migrated to the tested interior selector position when its transmitted focal matched the rated 75 mm minimum. Combined with variants 4–6, this strongly supports a focal-to-rated-endpoint relationship rather than a particular selector index or zero zoom position. Exact equality versus a nearby threshold remains untested. Both live focal words were changed together in variant 7; their individual roles are not yet isolated.

### 6C-19 isolate the second live focal word (v0.5.2)

Variant 8 retains variant 7 in every tested aperture and position field. At the second selector step (raw 0x1500), change only 0x05 pl[26..27] (frame offsets 32–33) from 750 to 850 (75 to 85 mm). The first live focal word 0x05 pl[24..25] stays at 750; both focal words in 0x28 and 0x35 stay at 750. The rated range stays 75–200 mm. All other selector steps report the normal equal focal pair; the position remains derived from the accepted index. Status AZ_FOCAL_MM reads the first live focal word; AZ_FOCAL_SECOND_MM reads the second. The split is restricted to the same Arsat AZ probe, not a production feature. Stored BINs and Production build flags remain unchanged.

Use standard Debug (`seeed_xiao`), cold start, and the same profile. Step through f/5 → f/5.6 → f/6.3 and back, allowing settled updates; no exposure is needed. At f/5.6 verify AZ_RAW=0x1500, AZ_FOCAL_MM=75, AZ_FOCAL_SECOND_MM=85 and AZ_ZOOM_POSITION=0x2AB. If expansion persists, the first live word matching the rated minimum is sufficient under these conditions despite the second not matching. If expansion disappears, the second word or agreement between the two may be required. The complementary split would isolate the other direction. No inference about the capture fields should be made from a UI-only test.

Host assertions cover the full sweep and the intentionally split live pair, with unchanged capture pairs and position. Compilation and hardware verification are pending.

### 6C-19 hardware result

Variant 8 (`5b2a4742a7a1ee257375ebbb84e05bdc86a97d07`) did not reproduce aperture-range expansion at f/5, f/5.6 or the other tested selector positions. Repeated transitions through the second selector step were observed. Final status confirms AZ_IRIS_PROBE_VARIANT=8, AZ_RAW=0x1500, AZ_FOCAL_MM=75, AZ_FOCAL_SECOND_MM=85, AZ_ZOOM_POSITION=0x2AB, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_CHANGES=14, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=8, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1 and FAILED_SESSIONS=0. A cold handshake succeeded. An initial live aperture-drive ramp from 0x1000 to 0x1500 was recorded; this is not evidence of independently selectable sub-f/5 positions. No capture, EXIF or short wake evidence was supplied.

Matching only the first live focal word to the declared wide endpoint is insufficient under these conditions. The second word may determine the range, or agreement between the two words may be required. The complementary split is needed to distinguish these possibilities.

### 6C-20 complementary live focal word split (v0.5.2)

Variant 9 retains variant 7 as its reference. At selector raw 0x1500, set 0x05 pl[24..25] to 850 (85 mm) and pl[26..27] to 750 (75 mm). Both capture focal pairs in 0x28 and 0x35 remain 750, rated endpoints remain 75–200 mm, rated apertures f/1–5, iris shift zero, maximum descriptors constant f/5, and normalized zoom position unchanged. This is the complementary condition to variant 8. All other selector positions report equal normal focal values. No changes to other profiles, stored BINs or Production configuration.

Use the standard Debug environment and the same Arsat AZ profile. After a cold start, move slowly through f/5, f/5.6 and f/6.3, and reverse. At the second step, confirm AZ_IRIS_PROBE_VARIANT=9, AZ_RAW=0x1500, AZ_FOCAL_MM=85, AZ_FOCAL_SECOND_MM=75 and AZ_ZOOM_POSITION=0x2AB. If expansion returns, the second-word endpoint match is sufficient in this configuration despite the first word not matching; if not, both words matching or another consistency condition may be required. No image is required for the UI outcome. Do not infer the meaning of either focal word for EXIF from this test alone.

Host assertions cover the complementary split, unchanged capture pairs, all Arsat selector steps and unaffected AZ profiles. Compilation and hardware verification are pending.

### 6C-20 hardware result

Variant 9 (`0e10735470526dba1e8539db9409c22abfddfd07`) reproduced aperture expansion exclusively at f/5.6. Final status confirms first live focal word 85 mm, second 75 mm, raw 0x1500, position 0x2AB, maximum descriptor 0x2D, iris shift zero, variant 9 and AZ_CHANGES=9. APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=4, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1 and FAILED_SESSIONS=0. The sequence includes captures at f/5.6 and f/6.3, both preceded by 0x1B (raw 0x1500 and 0x1555 respectively).

| Field | DSC04924.JPG | DSC04925.JPG |
|---|---|---|
| FocalLength (EXIF and Sony) | 75 mm | 90 mm |
| LensZoomPosition | 4% | 8% |
| FNumber | f/5.6 | f/6.3 |
| MaxApertureValue | f/1 | f/5 |
| SonyMaxApertureValue | f/5 | f/5 |
| LensSpec / LensInfo | E 75-200mm F1-5 / 75-200mm f/1-5 | Same |
| FocusMode | Manual | Manual |

Both images retain the original Arsat AZ model and unknown Sony lens ID. Supplied EXIF excerpts, not independently extracted from original JPEGs. Unlike the previous f/1 exposure at the first selector step, expansion at the second step does not force FNumber to f/1 or suppress 0x1B. The second live focal word matching the rated minimum is sufficient under the tested conditions; matching the first word is not. Capture focal pairs and second live focal were equal in these exposures, so the EXIF result cannot isolate the focal metadata source.

The investigation goal is dynamic aperture-range control beyond the minimum rated focal length. The endpoint behavior alone does not achieve that goal. The upstream [0x05 field map](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x05.md) describes the two focal words and aperture descriptors; the [0x08 field map](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x08.md) distinguishes the static rated endpoint aperture bytes from the AV limits and does not establish an a6000 interior-zoom range algorithm.

### 6C-21 isolate the rated tele aperture (v0.5.2)

Variant 10 uses the tested variant 4 reference: 80–200 mm rated and accepted focal range, equal normal live and capture focal words, dynamic 0x06 zoom position, zero iris shift, and constant f/5 maximum descriptors. Change only the rated tele maximum aperture in 0x08 pl[21] from BCD 0x50 to 0x28 (f/2.8). Rated wide aperture stays f/1, and the static AV range in pl[0..3] remains f/5–81. This preserves a normal direction of the rated variable-aperture curve and distinguishes the tele nameplate value from the unchanged f/5 static limit. No dynamic endpoint spoofing, new map, BIN modification, other-profile changes or Production changes.

Use standard Debug (`seeed_xiao`) and the same Arsat AZ profile with a cold session. Check the range/readouts at settled 80, 85, 100, 140, 195 and 200 mm, then return to 80 mm. Record any newly accessible aperture range and automatic selector changes. Compare whether expansion to f/2.8 occurs at the rated long endpoint only, across interior positions, or not at all. Representative EXIF is optional unless the UI outcome is ambiguous; MaxApertureValue and SonyMaxApertureValue are the useful discriminators. The existing AZ map still rejects values below f/5, and the synthetic nameplate is not a production feature.

If interior maximum aperture follows the new tele nameplate, the previous interior f/5 limit may have been a fallback to that endpoint. If only 200 mm changes, both endpoints may be special cases. If neither changes, the interior/tele limit is controlled by another mechanism or is clamped. These outcomes motivate a separate live-range probe; none alone establishes general dynamic control. Host assertions cover the altered byte, checksum, unchanged focal sweep, position and other AZ profiles. Compilation and hardware verification are pending.

### 6C-21 hardware result

Variant 10 (`ccb3e369459c732d94c0898654e9702c65b63576`) reproduced a displayed wide limit of f/1 at 80 mm and f/2.8 at the other tested focal lengths, including 200 mm. On returning from 85 to 80 mm, the indicated aperture briefly showed f/2.8 before f/1. One dial step toward a narrower aperture immediately selected f/5.6. Intermediate settings between the displayed f/1 and f/5.6 could not be reached by the dial. The apparent expanded range must therefore be distinguished from actual selectable AV values. No interpolation was observed. The tele nameplate aperture affects the displayed limit at intermediate focal lengths even with the static AV maximum and live descriptors fixed at f/5.

The supplied log includes a complete settled 80–200–80 mm sweep, repeated endpoint transitions and a successful short wake after 0x16. Final status confirms variant 10, both focal words 80 mm, AZ_RAW=0x14AA, AZ_ZOOM_POSITION=0, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_CHANGES=56, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=27, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1, FAILED_SESSIONS=0, WAKE_SUCCESS_COUNT=1, WAKE_RETRY_COUNT=0 and WAKE_COLD_REINIT_COUNT=0. No new EXIF evidence was supplied. The initial ARMED snapshot was before a detected camera supply and is not a failed session.

The current working hypothesis is two independent limits: the nameplate-derived UI/metadata limit, selected according to the second live focal word, and the actual dial limit, possibly based on the static 0x08 AV maximum and/or adapter-class 0x05 aperture descriptors. The [upstream aperture descriptor analysis](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x05.md#the-aperture-descriptor-pl4459) reports zero descriptors on eight native lenses and populated descriptors on the three tested adapter devices; this does not establish the a6000 range algorithm. Do not remove descriptor fields or change lens class in the same experiment as the static AV limit.

### 6C-22 isolate the static body-facing AV maximum (v0.5.2)

Variant 11 uses variant 10 as its reference. Change only 0x08 pl[0..1], the initial body-facing maximum aperture AV, from 0x14AA (f/5) to 0x1000 (f/1). Apply the override after deriving az_lo/az_hi and identifying the exact Arsat AZ profile, before updating the checksum. Rated apertures remain f/1–2.8, rated and current focal lengths 80–200 mm, iris shift zero, live maximum descriptors 0x2D, current-aperture templates and capture replies unchanged, and the internal accepted AZ map remains f/5–81. AZ_WIRE_AV_MAX reports the actual maximum AV field of the outgoing 0x08 template. Sub-f/5 grid values remain outside the stored AZ map and must not change its accepted focal state. Other profiles and BINs remain unchanged. Production build flags are unchanged.

Use standard Debug (`seeed_xiao`) and a cold session with the existing Arsat AZ profile. Verify AZ_IRIS_PROBE_VARIANT=11, AZ_WIRE_AV_MAX=0x1000, AZ_MAX_DESCRIPTOR=0x2D and AZ_IRIS_SHIFT_MAX=0. At 80 mm, turn the dial slowly from the wide limit toward narrower values, explicitly observe whether intermediate f/1.1–4.5 positions become available, and distinguish UI values from settled 0x03 raw samples. Then reach f/5.6 / 85 mm and repeat the reverse direction, noting whether the dial can select f/4.5 or lower and whether returning to f/5 triggers a focal update to 80 mm. The reported focal remains the last accepted map state when sub-f/5 AV is selected; this is intentional. No full focal sweep or JPEG is required unless needed to resolve ambiguity. If wider AV positions become accessible, the static limit contributes to the actual dial restriction; if not, another field or adapter-class path remains a candidate. Neither result alone demonstrates dynamic control.

Host assertions cover the altered static AV word and checksum, the unchanged internal map, rejection of exact sub-f/5 grid values, all normal selector steps and unrelated profiles. Compilation and hardware verification are pending.

### 6C-22 hardware result

Variant 11 (`ecdab15818d79213ecb717b63ed2b5a225ab109b`) made the previously unavailable intermediate aperture settings accessible using the body dial. The supplied log records the reverse traversal from 0x14AA through 0x1455, 0x1400, 0x13AA, 0x1355, 0x1300, 0x12AA, 0x1255, 0x1200, 0x11AA, 0x1155, 0x1100, 0x10AA, 0x1055 and 0x1000, followed by the forward traversal back to 0x14AA and 0x1500. During the sub-f/5 traversal the focal state did not change; the transitions between 80 and 85 mm followed the original map. The last logged live AV is 0x1455 at t=56964 ms, whereas the status at t=75027 ms retains AZ_RAW=0x14AA and both focal words at 80 mm. This distinction between incoming live AV and last accepted AZ index is intentional.

Final status confirms variant 11, AZ_WIRE_AV_MAX=0x1000, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_CHANGES=4, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=14, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1 and FAILED_SESSIONS=0. No capture, EXIF or short wake evidence was supplied.

Changing the static 0x08 AV maximum alone relative to variant 10 made sub-f/5 settings genuinely selectable even with f/5 live descriptors. This establishes that the static init limit contributes to the actual dial range. It does not establish that the descriptor never affects the dial range, nor demonstrate dynamic narrowing at an interior focal length. The previous negative live-descriptor tests were conducted with the static maximum still at f/5; a new test with the widened static range is warranted.

### 6C-23 dynamic maximum descriptor step with wide static AV range (v0.5.2)

Variant 12 uses variant 11 as its reference. Change only the three live maximum descriptor bytes 0x05 pl[44], pl[46] and pl[51] from the constant 0x2D (f/5) to a step function: 0x2D at 80 mm, 0x38 (f/8, AV 0x1600) at 85–200 mm. Apply through the existing main-context descriptor update, including the cold profile default. The widened static AV range remains f/1–81, rated apertures f/1–2.8, zero iris shift, and the original accepted AZ map f/5–81. Current-aperture and capture templates, focal fields, identity and position are unchanged. This deliberately inconsistent descriptor is a diagnostic probe, not a physical lens model. Other profiles, BINs and Production build flags remain unchanged.

Use standard Debug (`seeed_xiao`), a cold session, and the same Arsat AZ profile. Establish the initial behavior at 80 mm and confirm AZ_MAX_DESCRIPTOR=0x2D, AZ_WIRE_AV_MAX=0x1000. Slowly select the first step to 85 mm (raw 0x1500) and observe whether f/5.6 remains selectable after the descriptor becomes 0x38, whether the body forces a higher AV (e.g. f/8), and whether the indicated or actual dial range changes. If stable, try f/6.3 and f/7.1, then return toward f/5. Record status at 85 mm or at the resulting automatically selected position. A descriptor-driven clamp could feed back into the AZ map and prevent returning to the wide state; do not force repeated transitions in that case, record the result and restore variant 11 if necessary. No capture is required for the dial-limit test.

If the live descriptor step forces a new selectable limit, this provides evidence of dynamic range control under the widened static limit. If the body still permits f/5.6, f/6.3 and f/7.1 after the step, the tested descriptor fields are insufficient to impose the f/8 dial limit in this configuration. A separate native/adapter-path or iris shift probe may then be considered. Host assertions cover the descriptor step, unchanged static range and accepted map, and other AZ profiles. Compilation and hardware verification are pending.

### 6C-23 hardware result

Variant 12 (`3cffd4a7790c4f23f6797466595a0fa6ed3e7df1`) did not produce an observed change of the selectable aperture range at any tested focal length. The log shows settled f/5.6, f/6.3 and f/7.1 values in both directions, including after returning from 120 mm. No forced f/8 clamp was observed. The final status was taken at 80 mm and confirms variant 12, AZ_WIRE_AV_MAX=0x1000, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_CHANGES=16, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=8, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1 and FAILED_SESSIONS=0. The expected intermediate descriptor 0x38 follows from the tested code, but no intermediate status snapshot or independent outgoing frame capture was supplied. No capture, EXIF or short wake evidence was supplied.

The dynamic maximum descriptor step alone did not demonstrate dynamic dial-limit control even with the widened static AV range. This does not exclude an interaction with a nonzero iris shift declaration.

### 6C-24 iris shift interaction with wide static AV range (v0.5.2)

Variant 13 retains variant 12, including the static AV range f/1–81, rated f/1–2.8, original accepted map f/5–81 and live descriptor step f/5 at 80 mm to f/8 at all other focal lengths. Change only the low 12 bits of 0x08 pl[25..26] from zero to 0x300, the AV difference between the rated f/1 and f/2.8 endpoints (three stops). Preserve the upper nibble and all other aperture-ring fields. The [upstream aperture-ring analysis](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/lens_aperture_control.md#1-the-declaration--message-0x08-pl2326) identifies this field as b12_IrisZmFNoShiftMax on A7 IV firmware, but its units and use are not traced. The AV interpretation is a test hypothesis, not a confirmed meaning on a6000. The descriptor step intentionally exceeds the rated aperture difference and remains unchanged from variant 12 to isolate the new field. Other profiles, BINs and Production build flags are unchanged.

Use standard Debug (`seeed_xiao`) and a cold session with the existing Arsat AZ profile. At 80 mm verify variant 13, AZ_IRIS_SHIFT_MAX=0x300, AZ_WIRE_AV_MAX=0x1000 and AZ_MAX_DESCRIPTOR=0x2D. Move slowly to f/5.6, pause and request status at 85 mm (AZ_MAX_DESCRIPTOR=0x38 expected); then test f/6.3 and f/7.1 and return toward f/5. Record any forced aperture shifts, actual dial limits and display changes. If a clamp prevents return, record the resulting state rather than force further changes. No full sweep or JPEG is required. If the combined condition remains negative, avoid further arbitrary Iris Shift values without evidence; investigate a different protocol path or defer until a native variable-aperture zoom capture is feasible. Host assertions cover the shift, checksum and unchanged descriptor step and mapping. Compilation and hardware verification are pending.

### 6C-24 hardware result

Variant 13 (`af3604f1ba328e5631394f187d2ac17b4219af12`) showed no new dial restriction. At 130 mm the selector was swept rapidly toward the wide limit, crossing the original map minimum without a settled update, and continued to 0x1000. Final status retained the last accepted 130 mm, raw 0x1800, position 0x1AAB, descriptor 0x38, Iris Shift 0x300, wire AV maximum 0x1000 and variant 13. AZ_CHANGES=20, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=8, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1, FAILED_SESSIONS=0. Thus the f/8 descriptor and nonzero shift were confirmed while the body reached f/1. No capture, EXIF or short wake evidence was supplied. Further speculative dynamic range probes are deferred pending passive native variable-aperture zoom capture.

### 6C-25 manual capture aperture with unreachable rated wide endpoint

Variant 14 returns to the original f/5–81 static and accepted map limits, constant f/5 descriptors, zero iris shift and normal 80–200 mm focal/position reporting. Declare a synthetic 79–200 mm f/4.5–5 nameplate (0x08 pl[16..21]); the BCD minimum uses integer millimetres, not 79.9 mm. The actual map never reaches the declared 79 mm endpoint. The original 80 mm default is loaded before the bus is enabled and is present in the first 0x05 and capture templates; no new startup delay or unsolicited packet is added. This does not guarantee that the body never transiently displays the rated f/4.5 at initialization.

Set manual aperture support in 0x08 pl[24] bit 6, leaving the mechanical-ring flag unchanged (clear). As described by [upstream](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/lens_aperture_control.md), use 0x05 pl[17..18]=0x1455 and pl[19] bit 0 only during the observed 0x03 flags=0x18 preparation phase. Any other observed phase clears validity, and cold/short-session reset clears the phase. This phase may include half-press without capture; it is not a proven shutter-open indication. ISR only latches the phase; main context prepares the normal and direct status reply, including the long form before copying. The existing virtual aperture drive fields, 0x1B, focal mapping and capture packet aperture fields are untouched. No physical iris measurement is implied: f/4.5 is the fixed experimental wide-open assumption. AZ_MANUAL_ACTIVE reports the latched phase and AZ_MANUAL_REPORTS counts prepared manual 0x05 status frames, not confirmed body receipt. Prime, DZ, other AZ profiles and BINs remain unchanged. Production variant 0 remains unchanged.

Use standard Debug (`seeed_xiao`), cold start. Confirm the dial starts at f/5 and can select the original AZ range. At 80 mm and at a distinct interior focal (e.g. 105 mm / f/9), half-press, capture and release, then inspect JPEG FNumber, MaxApertureValue, SonyMaxApertureValue, focal length, LensSpec and LensZoomPosition. Check AZ_MANUAL_REPORTS increases and AZ_MANUAL_ACTIVE returns to zero after release, and verify continued dial operation. If manual support affects normal dial availability or exposure behavior, record it as a negative result; do not treat the synthetic nameplate as production behavior. The absolute report is documented for A7 IV firmware, not verified on a6000. If FNumber remains virtual despite prepared reports, the current capture-phase mechanism is insufficient; alternative declaration or timing may be considered separately. Host assertions cover the synthetic endpoint, unchanged map, validity transitions, reset, constant aperture report and other AZ profiles. Compilation and hardware verification are pending.

### 6C-25 hardware result

Variant 14 (`732a9d770c7aa2e0ee16186c650519ec1ff00b97`) retained the f/5 dial minimum throughout the tested focal range. The synthetic 79–200 mm f/4.5–5 nameplate was reflected in the supplied EXIF excerpts, while actual focal lengths remained correct.

| Field | DSC04926.JPG | DSC04927.JPG |
|---|---|---|
| FocalLength (EXIF and Sony) | 80 mm | 105 mm |
| LensZoomPosition | 0% | 21% |
| FNumber | f/5 | f/9 |
| MaxApertureValue | f/5 | f/5 |
| SonyMaxApertureValue | f/5 | f/5 |
| LensSpec / LensInfo | E 79-200mm F4.5-5 / 79-200mm f/4.5-5 | Same |

Both images retain the Arsat AZ model name and manual focus. Original JPEGs were not independently inspected. The first preparation interval spans approximately t=36666–38688 ms, the second t=44791–46252 ms. The latter includes 0x1B raw 0x1655; no 0x1B was observed in the first exposure excerpt. Final status confirms variant 14, AZ_WIRE_AV_MAX=0x14AA, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_MANUAL_ACTIVE=0, AZ_MANUAL_REPORTS=152, AZ_CHANGES=5, AZ_FOCAL_MM=105, AZ_RAW=0x1655, AZ_ZOOM_POSITION=0xD55, APERTURE_EVENTS_DROPPED=582, BAD_FRAMES=9, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=2, FAILED_SESSIONS=1 and MODE=SUSPENDED after 0x16. The manual report count confirms preparation of status frames, not their acceptance by the body; diagnostic event loss also limits conclusions from missing log entries. The absolute report with manual support alone did not override FNumber.

### 6C-26 mechanical aperture ring declaration

Variant 15 retains every variant 14 parameter, including the unreachable 79 mm rated endpoint, f/4.5–5 nameplate, f/5–81 static and internal AZ limits, constant f/5 descriptors, zero iris shift, and the same phase-gated absolute manual aperture report (0x1455 during 0x03 flags=0x18). Change only the mechanical-ring declaration: set 0x08 pl[24] bit 5 (0x20), keeping bit 6 (0x40) for manual aperture support. Preserve the other bits. The [upstream aperture-ring analysis](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/lens_aperture_control.md#1-the-declaration--message-0x08-pl2326) identifies this as b_IsIrisRingTypeMecha on A7 IV firmware. Its effect on the a6000 dial and EXIF is not established. Do not change the report timing or capture-packet aperture fields in this experiment.

Use standard Debug (`seeed_xiao`) with a cold session and the same Arsat AZ BIN. Confirm variant 15, f/5 dial minimum, normal focal selection, and whether half-press changes the display or disables the dial. Repeat captures at 80 mm (f/5) and 105 mm (f/9), checking FNumber, focal length, MaxApertureValue and SonyMaxApertureValue. Verify AZ_MANUAL_REPORTS increases and AZ_MANUAL_ACTIVE clears after release. If the mechanical declaration disables the selector, record the behavior and stop; it is not an acceptable production solution. If EXIF remains virtual, a separate timing probe may be considered. Host assertions cover the added flag, unchanged bounds, manual report lifecycle and unaffected profiles. Production flags and BINs remain unchanged. Compilation and hardware verification are pending.

### 6C-26 hardware result

Variant 15 (`8a03bf8062b9f52dfa4ff0924e00556c3ecbdab2`) did not alter the observed dial behavior or capture aperture metadata relative to variant 14.

| Field | DSC04928.JPG | DSC04929.JPG |
|---|---|---|
| FocalLength (EXIF and Sony) | 105 mm | 80 mm |
| LensZoomPosition | 21% | 0% |
| FNumber | f/9 | f/5 |
| MaxApertureValue | f/5 | f/5 |
| SonyMaxApertureValue | f/5 | f/5 |
| LensSpec / LensInfo | E 79-200mm F4.5-5 / 79-200mm f/4.5-5 | Same |

Both images retain manual focus and the Arsat AZ model. Original JPEGs were not independently inspected. A separate half-press interval t=35070–38072 ms has flags 0x18 without a capture sequence. Subsequent capture intervals at 105 and 80 mm also use 0x18; 0x1B raw 0x1655 appears at 105 mm but not in the supplied 80 mm sequence. Final status confirms variant 15, AZ_MANUAL_REPORTS=230, AZ_MANUAL_ACTIVE=0, AZ_CHANGES=5, AZ_WIRE_AV_MAX=0x14AA, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=13, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1, FAILED_SESSIONS=0 and MODE=SUSPENDED after 0x16. The startup drive ramp settled at raw 0x1655, so the accepted focal initially changed to 105 mm; this is consistent with a retained body aperture setting, not proof of an incorrect initial focal template. The mechanical ring declaration did not establish an EXIF override. Prepared reports do not establish that the camera consumed the field.

### 6C-27 continuous absolute manual aperture report

Variant 16 retains variant 15 and changes only the timing of the absolute manual aperture report: 0x05 pl[17..18]=0x1455 and pl[19] bit 0 stay valid from the initial status template onward, across all 0x03 phases and short wake resets. Both manual support and mechanical-ring flags remain set. The current drive fields, capture aperture fields, focal mapping, static AV range and synthetic nameplate remain unchanged. Continuous validity is a diagnostic control to test whether the body latches manual mode or aperture before the half-press phase; it is not intended as the final AZ design. AZ_MANUAL_ACTIVE now means effective report validity, not necessarily a capture phase; for variant 16 it stays one while the target profile is selected. AZ_MANUAL_REPORTS counts template preparations, including the cold initialization preparation, not wire acknowledgements.

The upstream [0x05 field map](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x05.md) places the manual report within the 105-byte form; [0x0A](https://github.com/weiziqian/E-mount-protocol-RE/blob/main/docs/msg_0x0A.md) documents ff 7f on all sampled a6000 sessions. Under the A7 IV field-bitmap interpretation this requests field 3. That does not prove that the a6000 consumes manual aperture values. Status now includes STATUS05_LEN and FIRST_0A_PAYLOAD from the existing first-request capture; the latter is not necessarily the latest request or a particular cold session after rearm. The same offsets are preserved by both short and long status paths.

Use standard Debug (`seeed_xiao`), cold start. Request status while idle, before half-press; verify variant 16, AZ_MANUAL_ACTIVE=1 and increasing report count. Observe whether aperture display or body dial behavior changes. If selection remains functional, capture at 80 and 105 mm and compare FNumber and focal length. If the dial is disabled, record that and stop the trial. A negative result would exclude phase gating as the sole explanation under this declaration, but not prove absence of manual aperture support (e.g. body-side clamping to f/5 or lens-class conditions remain possible). Host assertions cover continuous validity in all tested phases, reset, unchanged drive and unaffected profiles. BINs and Production flags remain unchanged. Compilation and hardware verification are pending.

### 6C-27 hardware result

Variant 16 (`5aedff58645cf9b9ab0fb4fbab56e0112742825e`) did not lock or alter the body aperture dial. At 105 mm the exposure preparation and capture sequence retained raw 0x1655, including 0x1B. The body playback reported the selected virtual aperture, not the continuously reported manual f/4.5. EXIF was not independently extracted for this trial. Final status at 80 mm confirms AZ_MANUAL_ACTIVE=1, AZ_MANUAL_REPORTS=1701, AZ_WIRE_AV_MAX=0x14AA, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_CHANGES=6, APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=3, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1 and FAILED_SESSIONS=0. Continuous reporting does not establish an override and excludes phase gating as the sole explanation in this configuration.

An additional protocol finding is STATUS05_LEN=117 and FIRST_0A_PAYLOAD=FF FF 03 00 00 00 00 00 3F 00 00 00 00 00 00 00 in this a6000 session. This differs from the previously documented a6000 observations of ff 7f and 105-byte status. The negotiated long form includes the manual aperture field at the same offsets as the short form. The status shows the locally selected transmission length and the first captured 0x0A payload, not a separate passive measurement of outgoing frames. The finding is independent of whether the body actually consumes the manual aperture field.

### 6C-28 in-range absolute manual aperture report

Variant 17 retains variant 16 exactly except for the absolute manual AV value in 0x05 pl[17..18]: replace 0x1455 (f/4.5) with 0x1600 (f/8). The manual validity bit remains continuously set, both aperture-ring declaration flags remain set, the static AV and selector range remains f/5–81, the synthetic 79–200 mm f/4.5–5 nameplate remains unchanged and current drive/capture fields and focal mapping remain unmodified. This tests whether the previous report was ignored because f/4.5 was outside the declared static AV range. f/8 is deliberately an interior value, distinct from the tested selector values; no physical iris measurement is implied.

Use standard Debug (`seeed_xiao`), cold start. Confirm variant 17 and AZ_MANUAL_ACTIVE=1. Check dial operation and take photographs at 80 mm (virtual f/5) and 105 mm (virtual f/9), not at the f/8 selector position (100 mm). Body playback is a useful preliminary check; actual EXIF FNumber and focal length are preferred for the final evidence. A successful result would produce f/8 at both tested focal lengths without losing the selector. If the result remains negative, stop speculative aperture-range and manual-override probes, document the consolidated findings and reassess the next direction before further implementation. No automatic follow-on probe is planned. Host assertions cover the in-range value, continuous validity, unchanged drive and other profiles. Production flags and BINs remain unchanged. Compilation and hardware verification are pending.

### 6C-28 hardware result

Variant 17 (`6aa6baefb0214902a19845f0db6fd59db6950f96`) was negative. The body playback of both photographs reported the virtual selector aperture rather than the continuously reported in-range f/8. The log shows settled 80 mm / 0x14AA at the first preparation and capture (t=24322–25463 ms), and 115 mm / 0x1700 at the second (t=30245–31985 ms), including 0x1B raw 0x1700 at t=31754 ms. No 0x1B was observed in the first sequence. The second capture was at 115 mm (f/11), not the originally suggested 105 mm; both actual test positions differ from the manual f/8 report. Original images and extracted EXIF were not supplied for this trial; playback is the evidence for the reported capture aperture.

Final diagnostic status confirms variant 17, AZ_MANUAL_ACTIVE=1, AZ_MANUAL_REPORTS=1408, AZ_FOCAL_MM=115, AZ_FOCAL_SECOND_MM=115, AZ_RAW=0x1700, AZ_CHANGES=4, AZ_ZOOM_POSITION=0x12AB, AZ_MAX_DESCRIPTOR=0x2D, AZ_IRIS_SHIFT_MAX=0, AZ_WIRE_AV_MAX=0x14AA, STATUS05_LEN=117 and FIRST_0A_PAYLOAD=FF FF 03 00 00 00 00 00 3F 00 00 00 00 00 00 00. APERTURE_EVENTS_DROPPED=0, BAD_FRAMES=3, UART_ERRORS=0, REQUEST_DROPPED=0, SESSION_COUNT=1 and FAILED_SESSIONS=0. After 0x16, shutdown entered suspended mode and subsequent supply loss returned the emulator to ARMED (WAKE_COLD_REINIT_COUNT=1); no new cold handshake or short wake was tested. The active flag in ARMED reflects configured continuous report validity, not ongoing transmission.

An out-of-range manual value is not a sufficient explanation for the negative results: f/8 is within the static range f/5–81 and the declared maximum f/5 at the actual focal lengths. The result does not prove that the a6000 lacks all support for manual iris reporting. No independently captured outgoing status frames or body-side decoding traces were supplied. No further speculative variant is planned.

### 6C consolidated findings and disposition — 2026-12-01

**Scope.** These conclusions apply to the tested Sony a6000, Ukiyo v0.5.1/v0.5.2 native-MF emulation, and the specified Arsat AZ profiles/variants. They are not universal statements about all E-mount cameras or lens classes. The evidence consists of supplied serial logs, camera UI observations and ExifTool excerpts; original JPEGs and passive wire captures were not independently inspected. A field's interpretation in A7 IV firmware is a hypothesis for the a6000 until verified.

| Finding | Evidence and limits |
|---|---|
| 6A zoom identity and 6B default focal selection work. | Arsat descriptor and custom 189 mm capture; later 180 mm DZ and Helios prime capture regression (6C-2). Full release regression is still pending. |
| AZ can select and record focal length dynamically. | 6C-3 reports 80, 100, 130, 200 mm in both focal tags. Arsat standard map spans 25 positions from 80–200 mm in 5 mm increments, using f/5–81. Full sweeps appear in later logs. Other AZ profiles require separate dynamic hardware acceptance. |
| Stable 0x03 aperture values can drive selection. | Equal fields, flags 0x1C/0x18, exact AV grid and 200 ms dwell filter transient drive values; 0x1B can synchronize a valid capture target. 0x18 also occurs with half-press alone; 0x1B is not observed at every exposure. Body-selected aperture and last accepted AZ index can differ after a rapid sweep or a value outside the map. This is not a direct mechanical encoder or proof of deliberate selection; retained body settings can change the initial focal after handshake. |
| Normalized 0x06 position reporting works in MakerNotes. | 6C-4: 0%, 25%, 100% at 80, 110, 200 mm; 6C-16 fixes position to zero without removing the wide/tele declaration behavior. Individual position-word roles remain unisolated. No focal overlay was achieved; see issue #7. |
| Static body-facing maximum AV controls genuine dial accessibility. | 6C-22 changes only 0x08 pl[0..1] from 0x14AA to 0x1000 and allows the full intermediate f/1–5 sequence despite fixed f/5 live descriptors. This establishes a causal contribution, not the complete body-side limit algorithm. |
| Rated apertures and actual dial limits are distinct. | 0x08 pl[20..21] are BCD rated f-numbers. 6C-21 changes tele from f/5 to f/2.8 and the reported limit follows at all tested non-wide positions; no interpolation observed. A displayed f/1 can jump directly to f/5.6 when static maximum is f/5. EXIF MaxApertureValue and SonyMaxApertureValue can disagree (e.g. DSC04924). |
| Second live focal word controls the tested wide/tele declaration selection. | Variants 7/8/9: with declared min 75 mm, focal pairs 75/75 and 85/75 reproduce expansion at second selector step, 75/85 does not. Thus 0x05 pl[26..27] matching the rated wide endpoint is sufficient in this configuration, whereas the first word alone is not. Exact equality versus near-endpoint threshold remains unknown. Capture focal pairs and second live word were equal in EXIF tests; the source of the recorded focal is not isolated. |
| A fictitious inaccessible rated endpoint avoids wide-limit expansion. | Variants 14–17 declare 79–200 mm f/4.5–5 with actual map 80–200 mm and static f/5–81. Dial minimum f/5 retained and EXIF focal lengths correct in variants 14–15. This changes LensSpec/LensInfo to a synthetic spec, not an acceptable production improvement by itself. |
| Dynamic maximum descriptors and Iris Shift did not provide a usable dynamic limit. | 6C-12, 6C-14/15, 6C-23/24: changes in 0x05 pl[44,46,51] and the low 12 bits of 0x08 pl[25..26], alone or in tested combinations, were insufficient. Variant 13 confirms descriptor f/8, shift 0x300 and body reaching f/1 at accepted 130 mm. The shift encoding and other modes remain unverified. |
| Independent physical aperture reporting remains unresolved. | 6C-10/11 capture-reply overrides failed in EXIF. 6C-25/26 manual support and mechanical-ring flags plus phase-gated 0x05 pl[17..19] f/4.5 also failed in EXIF. Continuous f/4.5 and in-range f/8 failed in playback (6C-27/28). These findings exclude these tested configurations, not all manual-iris implementations. |
| a6000 can negotiate the 117-byte status form in this emulation. | Two sessions (variants 16 and 17) report identical first 0x0A payload FF FF 03 00 00 00 00 00 3F 00 00 00 00 00 00 00 and local STATUS05_LEN=117. Earlier upstream a6000 samples used FF 7F / 105. The manual report lies at the same offsets in both forms; the negotiated length alone does not establish body-side use of that field. Suitable for a separate upstream evidence note after checking a passive wire trace. |

**Practical limitation.** AZ uses the body aperture dial as an encoding of focal length. FNumber and aperture-related metadata may reflect the virtual selection rather than the actual iris or nominal optical specification. Neither AZ nor a manually set body aperture measures the physical iris. Do not treat virtual AV values as actual optical exposure data, including derived depth-of-field or hyperfocal calculations. Exposure consistency in supported modes must be checked separately. For conventional metadata control use DZ with a chosen focal length and a body aperture setting matching the physical ring where possible; for AZ, retain separate aperture notes or explicitly correct metadata after capture only from known values.

**Recommended next decisions (not yet implemented).**

1. End the dynamic range/manual capture override investigation at variant 17. Preserve the history and this evidence. Defer body-specific protocol research until a passive inline adapter can capture a native variable-aperture zoom at wide, intermediate and tele settings, with actual aperture-limit transitions, and if available a native manual-aperture-ring lens. Compare init descriptors, 0x0A negotiation, full 0x05/0x06 frames and exposure-phase traffic. The absent overlay and dynamic range may share a cause, but this is not established.
2. Before merging, agree on the documented opt-in AZ fallback versus a separately designed focal-selection/lock gesture. Keep DZ and prime behavior intact. No silent assumption of f/4.5 at capture and no automatic metadata correction without an actual aperture record.
3. Remove temporary runtime probes, synthetic nameplates and manual override flags from the eventual release implementation, retaining only verified behavior and useful diagnostics as agreed. Compare the current branch against the last pre-variable-aperture rollback reference `7d93ab811d65cba003837f64576cfbd46023ef44` before selecting the cleanup diff. Do not reset branch history. In particular, unchanged Production build flags do **not** establish unchanged runtime behavior: the current default variant 0 also enters the Arsat-specific variable-aperture override. Release cleanup must verify both build environments, not merely switch Debug back to variant 0.
4. Proceed with 6D only after the fallback/cleanup decision: run host tests and Debug/Production builds; verify all packaged profiles and USB/Flash behavior, native MF/focus aids, Arsat endpoints and intermediate selection/capture, startup with a retained body setting, fast dial and immediate capture, repeated captures, short wake/full reboot and other available lenses. Keep cross-body claims and physical aperture accuracy explicitly scoped. Do not tag v0.6.0 or mark Stage 6 fully accepted until these gates are satisfied.

The closure commit was documentation-only. The subsequent release candidate restores the pre-probe transport and selector implementation, retaining the complete historical evidence. See the implementation disposition below.

### 6C release candidate disposition

DZ and AZ are intentional alternatives. DZ preserves independent body aperture metadata; AZ sacrifices physical aperture reporting to select focal length. No focal-lock mode or speculative overrides remain. New v2 AZ BINs declare rated minimum one millimetre below the real map minimum, wide rated aperture as the smaller f-number of optical maximum and first selector position, and tele rated aperture as the first selector position (existing BCD rounding/cap). Actual AV bounds and current focal fields are unchanged. Older v2 profiles remain accepted with their original declarations; reprogram the new BIN for the revised declaration. Prime/DZ images remain unchanged. Both Debug and Production use the same cleaned runtime behavior. Hardware acceptance must cover Arsat, Sigma edge profile and Takumar telephoto map including 600 mm, plus regression of DZ/prime and wake. No version bump, merge or release until acceptance.

### 6D final AZ endpoint evidence — 2026-12-01

The supplied ExifTool excerpts for six JPEGs from the cleaned v0.5.2 candidate (`3d76f93f58ea363a27a73ff79db9e25d2dc3f2f0`) demonstrate all packaged AZ profile endpoints on Sony a6000.

| File | Profile | FNumber (virtual) | Both focal tags (mm) | Sony rated range (mm) | LensSpec | Zoom position |
|---|---|---:|---:|---|---|---:|
| DSC04933.JPG | Arsat AZ | 5 | 80 | 79–200 | E 79-200mm F4.5-5 | 0% |
| DSC04934.JPG | Arsat AZ | 81 | 200 | 79–200 | E 79-200mm F4.5-5 | 100% |
| DSC04935.JPG | Sigma TEST AZ | 1.1 | 21 | 20–35 | E 20-35mm F1.1 | 0% |
| DSC04936.JPG | Sigma TEST AZ | 2 | 35 | 20–35 | E 20-35mm F1.1 | 100% |
| DSC04937.JPG | Takumar TEST AZ | 90 | 600 | 134–600 | E 134-600mm F5 | 100% |
| DSC04938.JPG | Takumar TEST AZ | 5 | 135 | 134–600 | E 134-600mm F5 | 0% |

All six preserve the expected model name, Manual Focus, and no AF points used. The Takumar 600 mm capture also records 900 mm equivalent. MaxApertureValue and SonyMaxApertureValue both equal the selector minimum for each profile. The revised synthetic rated endpoints and independent actual focal range work as intended. The test records do not imply physical ownership or optical testing. Original JPEGs were not independently inspected. These excerpts establish endpoint capture acceptance, not full intermediate, wake, DZ/prime, Production-build or host-suite regression for the final candidate.

### Standard map revision

The first standard map slot is now 18 mm at f/1, rather than 20 mm. See the [map rationale and labelled JSON format](FOCAL_LENGTH_MAPS.md). No other slot moves. No existing catalog AZ range includes index zero, so all packaged BINs are retained byte-for-byte; the Sigma synthetic rated minimum of 20 mm is still one millimetre below its actual map minimum of 21 mm. A synthetic 18–28 mm fixture covers the new edge in generator and runtime loader tests. Hardware evidence for the new slot and execution of updated tests are pending. No version bump, merge or release in this change.

### Parallel body-powered standby observation

Completed 2026-11-29, 04:17–13:16 local time (Europe/Warsaw): 90% to 60% battery indication over 8 h 59 min (3.34 percentage points/hour). The body entered sleep after approximately one minute, then was switched OFF after approximately five minutes; the green hardware power LED remained illuminated at the end. Switching ON restored normal operation. The indication subsequently reached 59% during active display use. Detailed results, limitations and planned native-lens control are recorded in [Stage 5](STAGE5_CAMERA_POWER_POC.md#extended-body-powered-off-state-retention--2026-11-29). No power-management code is changed.

## Stage 6 feature closure — v0.6.0 (2026-12-01)

The maintainer selected the cleaned DZ/AZ implementation for the v0.6.0 development-preview milestone. Sirius AZ endpoint captures confirm 18 mm at virtual f/1 and 28 mm at virtual f/1.6, with matching EXIF/Sony focal tags, 0%/100% zoom position, MF and synthetic rated range 17–28 mm. The prior 18 mm hardware gate is satisfied. Full final-build host/production/lifecycle and cross-body regression remain open; this is a feature closure, not unconditional qualification. See [release notes](releases/v0.6.0.md). The monitoring branch is not included. Power optimization is deferred to Stage 7.
