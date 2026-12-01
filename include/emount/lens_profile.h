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
/* Main-context only: copy the accepted focal into all three TX templates. */
void ukiyo_az_apply_pending(void);
uint8_t ukiyo_az_map(void);
uint16_t ukiyo_az_focal_mm(void);
uint16_t ukiyo_az_focal_second_mm(void);
uint16_t ukiyo_az_current_raw(void);
uint32_t ukiyo_az_changes(void);
/* Temporary 6C-14 variants: 0=reference, 1=A reversed endpoints/curve,
 * 2=B zero shift, 3=C constant live descriptor,
 * 4=D zero shift and constant live descriptor (6C-15),
 * 5=as D, with fixed wide-end 0x06 zoom position (6C-16),
 * 6=as D, with rated minimum focal length 75 mm (6C-17),
 * 7=as 6, but second selector position reports 75 mm (6C-18),
 * 8=as 7, but second live focal word remains 85 mm (6C-19),
 * 9=as 7, but first live focal word remains 85 mm (6C-20),
 * 10=as 4, with rated tele aperture f/2.8 (6C-21),
 * 11=as 10, with initial wire AV maximum f/1 (6C-22),
 * 12=as 11, with live maximum descriptor f/5 at 80 mm, f/8 elsewhere (6C-23),
 * 13=as 12, with nonzero rated iris shift (6C-24),
 * 14=79 mm rated wide endpoint, f/4.5 manual capture report (6C-25),
 * 15=as 14, with mechanical aperture ring declaration (6C-26),
 * 16=as 15, with continuous absolute manual aperture report (6C-27),
 * 17=as 16, with in-range manual aperture f/8 (6C-28). */
#ifndef UKIYO_AZ_IRIS_PROBE_VARIANT
#define UKIYO_AZ_IRIS_PROBE_VARIANT 0
#endif
#if UKIYO_AZ_IRIS_PROBE_VARIANT < 0 || UKIYO_AZ_IRIS_PROBE_VARIANT > 17
#error "Invalid AZ iris probe variant"
#endif
uint8_t ukiyo_az_variable_max_probe(void);
uint8_t ukiyo_az_max_descriptor(void);
uint16_t ukiyo_az_iris_shift_max(void);
uint16_t ukiyo_az_wire_av_max(void);
/* Experimental manual aperture: ISR observes phase, main prepares 0x05. */
void ukiyo_az_manual_reset(void);
void ukiyo_az_manual_prepare_status(void);
uint8_t ukiyo_az_manual_active(void);
uint32_t ukiyo_az_manual_reports(void);
/* Experimental AZ-only 0x06 fields; main context, after MF override. */
uint16_t ukiyo_az_zoom_position(void);
void ukiyo_az_apply_zoom_position(void);
#ifdef __cplusplus
}
#endif
#endif
