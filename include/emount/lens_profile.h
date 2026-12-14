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
/* Reference branch: synthetic Sony optical state, main-context only. */
uint16_t ukiyo_ref_zoom_raw(void);
uint32_t ukiyo_ref_zoom_changes(void);
void ukiyo_ref_zoom_step(uint16_t direction, uint16_t speed);
void ukiyo_ref_controls(uint8_t ring, uint8_t rocker);
/* Main-context diagnostic local drive. 0=position, 1=ring, 2=rocker. */
void ukiyo_ref_local_zoom(uint8_t kind, uint16_t direction, uint16_t duration_ms);
void ukiyo_ref_local_stop(void);
uint32_t ukiyo_ref_pz_received(void);
struct ukiyo_ref_diag {
    uint32_t count, first_ms, last_ms;
    uint16_t length;
    uint8_t kind, id, sample_len, sample[32];
};
uint8_t ukiyo_ref_diag_get(uint8_t i, struct ukiyo_ref_diag *out);
void ukiyo_ref_diag_clear(void);
uint32_t ukiyo_ref_diag_dropped(void);
/* R05: bounded chronological sample of actual RX/TX frames. */
#define UKIYO_REF_CAPTURE_SLOTS 40u
#define UKIYO_REF_CAPTURE_BYTES 117u
struct ukiyo_ref_capture {
    uint32_t t_us;
    uint16_t length;
    uint8_t direction, sample_len;
    uint8_t data[UKIYO_REF_CAPTURE_BYTES];
};
void ukiyo_ref_capture_start(void);
void ukiyo_ref_capture_stop(void);
uint8_t ukiyo_ref_capture_get(uint8_t index, struct ukiyo_ref_capture *out);
uint8_t ukiyo_ref_capture_count(void);
uint32_t ukiyo_ref_capture_dropped(void);
uint16_t ukiyo_ref_descriptor(uint8_t id, uint8_t *out, uint16_t capacity);
void ukiyo_ref_status05(uint16_t aperture);
void ukiyo_ref_status06(uint16_t focus, uint8_t seq);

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
uint16_t ukiyo_az_current_raw(void);
uint32_t ukiyo_az_changes(void);
/* Experimental AZ-only 0x06 fields; main context, after MF override. */
uint16_t ukiyo_az_zoom_position(void);
void ukiyo_az_apply_zoom_position(void);
#ifdef __cplusplus
}
#endif
#endif
