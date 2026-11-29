#ifndef UKIYO_LENS_PROFILE_H
#define UKIYO_LENS_PROFILE_H
#include <stdint.h>
#define UKIYO_PROFILE_HEADER_SIZE 16u
#define UKIYO_PROFILE_SIZE 559u
#define UKIYO_PROFILE_FLASH_SIZE 8192u
#ifdef __cplusplus
extern "C" {
#endif
/* Fixed-layout v1 (fixed/DZ/legacy probe) or v2 (explicit AZ). Validation and staging only while bus idle.
 * Invalid staging leaves the previously selected profile unchanged. */
uint8_t ukiyo_profile_validate(const uint8_t *image, unsigned size);
uint8_t ukiyo_profile_stage(const uint8_t *image, unsigned size);
/* Try a read-only persistent image once per MCU boot (if enabled).
 * Return 1 if a valid image was staged from Flash. Never erases or writes. */
uint8_t ukiyo_profile_load_flash(void);
/* Copy active templates before cold handshake; fallback if none staged. */
void ukiyo_profile_apply(void);

/* v2 map tags. v1 always has AZ disabled, even if its limits match a map. */
#define UKIYO_AZ_NONE 0u
#define UKIYO_AZ_STANDARD 1u
#define UKIYO_AZ_TELEPHOTO 2u
/* Receive-side functions run in the validated frame ISR (or while IRQs are
 * disabled for session reset). They never modify TX buffers or do USB I/O. */
void ukiyo_az_observe(uint16_t first, uint16_t second, uint8_t flags, uint32_t ms);
void ukiyo_az_release(uint16_t raw);
void ukiyo_az_reset_candidate(void);
/* Main-context: publish accepted capture focal; live status may ramp. */
void ukiyo_az_apply_pending(void);
void ukiyo_az_snap_live(void);
uint8_t ukiyo_az_timing_probe(void);
uint16_t ukiyo_wire_lens_id(void);
uint16_t ukiyo_az_live_focal_raw(void);
uint8_t ukiyo_az_map(void);
uint16_t ukiyo_az_focal_mm(void);
uint16_t ukiyo_az_current_raw(void);
uint32_t ukiyo_az_changes(void);
/* Experimental AZ-only 0x06 fields; main context, after MF override. */
uint16_t ukiyo_az_zoom_position(void);
void ukiyo_az_apply_zoom_position(void);
/* RX cycle observer, reset with RX quiescent, periodic TX motion flag. */
void ukiyo_az_observe_cycle(uint8_t length, uint8_t frame);
void ukiyo_az_reset_status(void);
void ukiyo_az_apply_motion_status(void);
#ifdef __cplusplus
}
#endif
#endif
