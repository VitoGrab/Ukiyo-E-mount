/* Engine-owned frames and live packet buffers. Lens-specific templates are
 * loaded from a versioned binary profile before full initialization.
 * Original templates derived from the Techart implementation; see third_party. */
#include "emount_packets.h"
#include "emount.h"
#include "lens_profile.h"
#include "focal_length_maps.h"
#include <string.h>

/* A u16 as the two little-endian bytes of a template. */
#define EM_LO(v) ((uint8_t)((v) & 0xFFu))
#define EM_HI(v) ((uint8_t)(((v) >> 8) & 0xFFu))

/* An aperture value (256 x AV + 4096) as message 0x05's descriptor byte: 1/8
 * stop, 0x08 = f/1.0, rounded to nearest. */
#define EM_AV_DESC(av) ((uint8_t)(((av) - 3840u + 16u) / 32u))

/* An aperture value as message 0x08's nameplate f-number: F x 10 in BCD,
 * rounded to the nearest third of a stop on the marked series f/1.0 .. f/9
 * (0x11C0 -> 0x18, f/1.8). */
#define EM_AV_THIRDS(av) ((((av) - 4096u) * 3u + 128u) / 256u)
#define EM_F_BCD(av)     EM_F_BCD_T(EM_AV_THIRDS(av))
#define EM_F_BCD_T(t) ((uint8_t)(                                           \
	(t) ==  0 ? 0x10 : (t) ==  1 ? 0x11 : (t) ==  2 ? 0x12 : (t) ==  3 ? 0x14 : \
	(t) ==  4 ? 0x16 : (t) ==  5 ? 0x18 : (t) ==  6 ? 0x20 : (t) ==  7 ? 0x22 : \
	(t) ==  8 ? 0x25 : (t) ==  9 ? 0x28 : (t) == 10 ? 0x32 : (t) == 11 ? 0x35 : \
	(t) == 12 ? 0x40 : (t) == 13 ? 0x45 : (t) == 14 ? 0x50 : (t) == 15 ? 0x56 : \
	(t) == 16 ? 0x63 : (t) == 17 ? 0x71 : (t) == 18 ? 0x80 : 0x90))

/* Baseline packet values; native MF overrides are applied by emount.c. */
#define UKIYO_MF_08_PL7  0x80
#define UKIYO_MF_08_PL9  0x14
#define UKIYO_MF_08_PL85 0x80
#define UKIYO_MF_01_PL6 0x18
#define UKIYO_MF_01_PL7 0x5e

/* The stock mask plus bits 33 and 45, the 0x04 query records 0x22 and 0x2E
 * (pl[4] 80 -> 82, pl[5] 07 -> 27), as Sony natives and Yongnuo assert; and
 * bit 59, the Drive record 0x3C (pl[7] 50 -> 58), as Yongnuo asserts; and
 * bits 57 and 58, the paged optical file 0x3A/0x3B (pl[7] 58 -> 5e), as
 * Yongnuo asserts -- its last byte is now the DF's own; and bit 52, message
 * 0x35 (pl[6] 08 -> 18), as Yongnuo and TTArtisan assert.  Then minus the
 * ids this firmware has no handler for -- 0x17, 0x1E, 0x29, 0x2A and 0x2B
 * (pl[2] 60 -> 20, pl[3] 7d -> 5d, pl[5] 27 -> 20): an A7 IV refuses to
 * request an undeclared id, but asks for a declared one and waits for the
 * answer.  Then bit 46, the 0x2F row-index record (pl[5] 20 -> 60), as Sony
 * natives assert: without it the body sends the 20-byte 0x03 with no 0x2F
 * record and never asks for a row (emount.c, EM05_ROW_INDEX).  0x2B is the adapter re-identification message; Sony natives and
 * Yongnuo do not declare it, and a native is never asked for it.  0x02 stays
 * with the rest of pl[0]: every device measured, Sony's own included,
 * declares 0x01..0x08.
 *
 * 0x34 is declared (pl[6] 18, with 0x35).  An A7 IV sends it from its
 * release sequence as "move here within n ms" (msg_0x34.md); it is answered
 * with a move cut to what finishes in the time (emount.c, timed_move34). */
uint8_t em_msg_01[EM_LEN_01] = {
	/* +0x00 */ 0xf0, 0x29, 0x00, 0x02, 0x00, 0x01, 0xff, 0x9f,
	/* +0x08 */ 0x20, 0x5d, 0x82, 0x60, UKIYO_MF_01_PL6, UKIYO_MF_01_PL7, 0x00, 0x00,
	/* +0x10 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x18 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x20 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x9f, 0x03,
	/* +0x28 */ 0x55,
};

/* Live status buffer populated from the selected profile. */
uint8_t em_msg_05[EM_LEN_05];

/* Sized for the longest form: event and query-answer blocks extend the frame
 * past its 48-byte core (emount.c, em_pump_status). */
uint8_t em_msg_06[EM06_LEN_MAX] = {
	/* +0x00 */ 0xf0, 0x30, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00,
	/* +0x08 */ 0x00, 0x10, 0x00, 0x10, 0x10, 0x30, 0x10, 0x00,
	/* +0x10 */ 0x16, 0x00, 0x00, EM_LO(EM_DEFOCUS_SCALE), EM_HI(EM_DEFOCUS_SCALE), 0x1b, 0x06, 0x06,
	/* +0x18 */ 0xc6, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00,
	/* +0x20 */ 0x6c, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x28 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x6e, 0x02, 0x55,
};

uint8_t em_msg_07[EM_LEN_07];

/* Lens characteristics buffer. */
uint8_t em_msg_08[EM_LEN_08];

uint8_t em_msg_09[EM_LEN_09] = {
	/* +0x00 */ 0xf0, 0x14, 0x00, 0x02, 0x00, 0x09, 0x01, 0x01,
	/* +0x08 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x10 */ 0x00, 0x21, 0x00, 0x55,
};

uint8_t em_msg_0B[EM_LEN_0B] = {
	/* +0x00 */ 0xf0, 0x0b, 0x00, 0x02, 0x00, 0x0b, 0x60, 0x20,
	/* +0x08 */ 0x78, 0x00, 0x55,
};

uint8_t em_msg_0C[EM_LEN_0C] = {
	/* +0x00 */ 0xf0, 0x00, 0x00, 0x02, 0x00, 0x0c, 0x01, 0x19,
	/* +0x08 */ 0x00, 0x55,
};

uint8_t em_msg_0D[EM_LEN_0D] = {
	/* +0x00 */ 0xf0, 0x0a, 0x00, 0x02, 0x00, 0x0d, 0x01, 0x1a,
	/* +0x08 */ 0x00, 0x55,
};

uint8_t em_msg_10[EM_LEN_10] = {
	/* +0x00 */ 0xf0, 0x00, 0x00, 0x02, 0x00, 0x10, 0x00, 0x00,
	/* +0x08 */ 0x00, 0x55,
};

uint8_t em_msg_19[EM_LEN_19] = {
	/* +0x00 */ 0xf0, 0x00, 0x00, 0x02, 0x00, 0x19, 0x00, 0x00,
	/* +0x08 */ 0x00, 0x55,
};

uint8_t em_msg_1B[EM_LEN_1B];

/* pl[9..10]: zero aperture offset, independent of 0x08 request. */
uint8_t em_msg_28[EM_LEN_28];

/* The stock's unadvertised 0x35 template, with this lens's focal length and
 * the same two rows as message 0x28 (msg_0x35.md: the same content, rows split
 * by three bytes).  pl[8] = 01 as Yongnuo and TTArtisan send it (stock ff);
 * the secondary bytes pl[17..19] / pl[26..28] zeroed -- the stock's went with
 * its own rows.  pl[9..10] remains zero, as in message 0x28.
 * pl[0..3] is the subject distance, as message 0x28's: infinity until
 * emount.c writes it (the stock's 42 01 00 7f was another lens's 0.5 m). */
uint8_t em_msg_35[EM_LEN_35];

uint8_t em_msg_34[EM_LEN_34] = {
	/* +0x00 */ 0xf0, 0x20, 0x00, 0x02, 0x00, 0x34, 0x00, 0x00,
	/* +0x08 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x10 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x18 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x56, 0x00, 0x55,
};

uint8_t em_msg_3D[EM_LEN_3D] = {
	/* +0x00 */ 0xf0, 0x48, 0x00, 0x02, 0x00, 0x3d, 0x01, 0x00,
	/* +0x08 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x10 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x18 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x20 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x28 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x30 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x38 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	/* +0x40 */ 0x00, 0x00, 0x00, 0x00, 0x00, 0x88, 0x00, 0x55,
};

uint8_t em_msg_3F[EM_LEN_3F];

/* Binary profile v1: a fixed sequence of seven complete packet templates. */
#include "default_lens_profile.h"
#include "../ukiyo-e-mount/version.h"

static uint8_t staged_profile[UKIYO_PROFILE_SIZE];
static uint8_t profile_staged;
#if defined(UKIYO_PROFILE_FLASH) && UKIYO_PROFILE_FLASH
/* Absolute linker symbols, not objects stored in the profile region. */
extern const uint8_t __ukiyo_profile_start__[];
extern const uint8_t __ukiyo_profile_end__[];
static uint8_t flash_checked;
static uint8_t flash_loaded;
#endif
static const struct ea9_packet profile_frames[] = {
    {0x05, em_msg_05, EM_LEN_05}, {0x07, em_msg_07, EM_LEN_07},
    {0x08, em_msg_08, EM_LEN_08}, {0x1b, em_msg_1B, EM_LEN_1B},
    {0x28, em_msg_28, EM_LEN_28}, {0x35, em_msg_35, EM_LEN_35},
    {0x3f, em_msg_3F, EM_LEN_3F}
};

static uint16_t profile_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t profile_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t profile_crc32(const uint8_t *p, unsigned n)
{
    uint32_t crc = 0xffffffffu;
    while (n--) {
        crc ^= *p++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return crc ^ 0xffffffffu;
}

static uint16_t profile_sum(const uint8_t *p, unsigned n)
{
    uint16_t sum = 0;
    for (unsigned i = 1; i < n - 3; ++i) sum += p[i];
    return sum;
}

/* Decode two packed BCD bytes; invalid digits cannot represent a focal length. */
static int profile_focal_bcd(const uint8_t *p)
{
    unsigned a = p[0] >> 4, b = p[0] & 15u;
    unsigned c = p[1] >> 4, d = p[1] & 15u;
    if (a > 9u || b > 9u || c > 9u || d > 9u) return -1;
    return (int)(1000u * a + 100u * b + 10u * c + d);
}

static unsigned selector_raw(unsigned index)
{
    return 0x1000u + index * 256u / 3u;
}

/* A v1 image can match a map without carrying an explicit mode field.
 * This predicate only validates the virtual limits, never enables a mode. */
static uint8_t mapped_zoom_range(int wide, int tele, unsigned focal,
                                 unsigned max, unsigned min, unsigned now)
{
    if (tele <= wide) return 0u;
    const uint16_t *map = tele <= 210 ? ukiyo_focal_map_standard : ukiyo_focal_map_telephoto;
    unsigned lo = UKIYO_FOCAL_MAP_SIZE, hi = lo, current = lo;
    for (unsigned i = 0; i < UKIYO_FOCAL_MAP_SIZE; ++i) {
        if (map[i] == (unsigned)wide) lo = i;
        if (map[i] == (unsigned)tele) hi = i;
        if (map[i] * 10u == focal) current = i;
    }
    return lo < hi && hi < UKIYO_FOCAL_MAP_SIZE && current >= lo && current <= hi &&
           max == selector_raw(lo) && min == selector_raw(hi) && now == selector_raw(current);
}

uint8_t ukiyo_profile_validate(const uint8_t *image, unsigned size)
{
    unsigned offset = UKIYO_PROFILE_HEADER_SIZE;
    const uint8_t *f[7];
    if (!image || size != UKIYO_PROFILE_SIZE ||
        memcmp(image, "UKLP", 4) || profile_u16(image + 6) != size)
        return 0;
    const unsigned version = profile_u16(image + 4);
    const uint32_t map_tag = profile_u32(image + 12);
    if (version == 1u) {
        if (map_tag != 0u ||
            profile_crc32(image + offset, size - offset) != profile_u32(image + 8)) return 0;
    } else if (version == 2u) {
        /* The CRC covers the mode/map word as well as every frame. */
        if ((map_tag != UKIYO_AZ_STANDARD && map_tag != UKIYO_AZ_TELEPHOTO) ||
            profile_crc32(image + 12, size - 12) != profile_u32(image + 8)) return 0;
    } else return 0;
    for (unsigned i = 0; i < 7; ++i) {
        const struct ea9_packet *entry = &profile_frames[i];
        unsigned n = entry->len;
        const uint8_t *p = image + offset;
        if (offset + n > size || p[0] != 0xf0 || p[5] != entry->id ||
            profile_u16(p + 1) != n || p[3] != (i == 0 ? 1u : 2u) ||
            p[n - 1] != 0x55 || profile_u16(p + n - 3) != profile_sum(p, n))
            return 0;
        f[i] = p;
        offset += n;
    }
    if (offset != size) return 0;
    const uint8_t *status = f[0], *identity = f[1], *spec = f[2],
                  *iris = f[3], *capture = f[4], *capture35 = f[5], *name = f[6];
    unsigned focal = profile_u16(status + 30);
    unsigned max = profile_u16(spec + 6), min = profile_u16(spec + 8);
    unsigned now = profile_u16(status + 6);
    int wide = profile_focal_bcd(spec + 22);
    int tele = profile_focal_bcd(spec + 24);
    if (wide < 1 || wide > (tele ? 600 : 500) || tele < 0 || tele > 600) return 0;
    if (tele == 0) {
        if (focal != (unsigned)wide * 10u || spec[27] != 0u) return 0;
    } else {
        /* Stage 6A: constant maximum aperture and fixed reported focal. */
        if (tele <= wide || focal < (unsigned)wide * 10u ||
            focal > (unsigned)tele * 10u || spec[27] != spec[26]) return 0;
    }
    /* Exact v1 range probe exception; not a runtime mode marker. */
    const uint8_t extended_probe = (tele > 0 && max == 0x0F00u &&
                                    min == 0x1E00u && now == 0x0F00u);
    const uint8_t mapped_zoom = mapped_zoom_range(wide, tele, focal, max, min, now);
    if (version == 2u && (!mapped_zoom ||
        map_tag != (tele <= 210 ? UKIYO_AZ_STANDARD : UKIYO_AZ_TELEPHOTO))) return 0;
    if (!extended_probe && !mapped_zoom && (max < 4096u || min > 7168u || now > 5719u)) return 0;
    if (focal < 10u || focal > (tele ? 6000u : 5000u) || focal % 10u ||
        profile_u16(status + 32) != focal ||
        profile_u16(capture + 10) != focal || profile_u16(capture + 12) != focal ||
        profile_u16(capture35 + 10) != focal || profile_u16(capture35 + 12) != focal ||
        capture[15] || capture[16] ||
        capture35[15] || capture35[16] ||
        max > now || now > min ||
        profile_u16(status + 8) != now || profile_u16(iris + 6) != now ||
        profile_u16(iris + 8) != now ||
        status[50] != EM_AV_DESC(max) || status[52] != EM_AV_DESC(max) ||
        status[57] != EM_AV_DESC(max) || status[58] != EM_AV_DESC(min) ||
        spec[26] != (extended_probe ? 0x07u : EM_F_BCD(max)) ||
        identity[6] != 1u || identity[8] || identity[9] || identity[11] || identity[12] ||
        spec[13] != UKIYO_MF_08_PL7 || spec[15] != UKIYO_MF_08_PL9 ||
        spec[19] != 0xe1 || spec[91] != UKIYO_MF_08_PL85 ||
        name[6] || !name[7] || name[70]) return 0;
    uint8_t ended = 0;
    for (unsigned i = 7; i < 71; ++i) {
        if (!name[i]) ended = 1;
        else if (ended || name[i] > 127u) return 0;
    }
    return 1;
}

/* Receive-side selector state is independent of the diagnostic event queue.
 * One atomic byte publishes the latest accepted index to the main loop. All
 * mode/range fields are set only during cold apply with the bus idle. */
#define AZ_INVALID_INDEX 0xffu
#define AZ_SETTLE_MS 200u
#define AZ_MAX_SAMPLE_GAP_MS 100u
static uint8_t az_mode, az_lo, az_hi;
static uint8_t az_candidate = AZ_INVALID_INDEX;
static uint32_t az_candidate_since, az_last_sample;
static volatile uint8_t az_pending = AZ_INVALID_INDEX;
static uint8_t az_applied = AZ_INVALID_INDEX;
static uint32_t az_changes;
/* Temporary Arsat-only variable maximum aperture experiment. */
static uint8_t az_variable_max_probe;
static volatile uint8_t az_manual_phase;
static uint32_t az_manual_reports;

static uint8_t az_index(uint16_t raw)
{
    if (raw < 0x1000u || raw > 0x1D00u) return AZ_INVALID_INDEX;
    unsigned i = ((raw - 0x1000u) * 3u + 128u) / 256u;
    if (i >= UKIYO_FOCAL_MAP_SIZE || raw != selector_raw(i)) return AZ_INVALID_INDEX;
    return (uint8_t)i;
}

void ukiyo_az_reset_candidate(void)
{
    az_candidate = AZ_INVALID_INDEX;
}

void ukiyo_az_observe(uint16_t first, uint16_t second, uint8_t flags, uint32_t ms)
{
    if (!az_mode) return;
    /* 6C-25: use the observed preparation phase, not the USB event queue.
     * Clear on any other valid 0x03 phase, including initialization. */
    if (az_variable_max_probe && UKIYO_AZ_IRIS_PROBE_VARIANT >= 14)
        az_manual_phase = (uint8_t)(flags == 0x18u);
    /* First hardware experiment: only the two equal-field, non-init
     * states seen on a6000 in M. Other states cannot select a focal. */
    uint8_t index = az_index(first);
    if (first != second || (flags != 0x1Cu && flags != 0x18u) ||
        index < az_lo || index > az_hi) {
        ukiyo_az_reset_candidate();
        return;
    }
    if (index != az_candidate ||
        (uint32_t)(ms - az_last_sample) > AZ_MAX_SAMPLE_GAP_MS) {
        az_candidate = index;
        az_candidate_since = ms;
    }
    az_last_sample = ms;
    if ((uint32_t)(ms - az_candidate_since) >= AZ_SETTLE_MS)
        az_pending = index;
}

void ukiyo_az_release(uint16_t raw)
{
    if (!az_mode) return;
    uint8_t index = az_index(raw);
    /* On a6000 M, 0x1B is the actual dial target at capture. Accept an
     * exact in-range release command even before the live ramp settles. */
    if (index >= az_lo && index <= az_hi) {
        az_pending = index;
        ukiyo_az_reset_candidate();
    }
}

static void az_put_focal(uint8_t *p, unsigned offset, uint16_t value)
{
    p[offset] = EM_LO(value);
    p[offset + 1u] = EM_HI(value);
    p[offset + 2u] = EM_LO(value);
    p[offset + 3u] = EM_HI(value);
}

/* 6C-13: synthesize a narrower maximum as focal length increases.
 * Fourteen thirds of a stop across 80..200 mm, rounded to the nearest
 * 1/3 EV selector step. Match the experimental f/1..5 nameplate.
 * Keep the three maximum-related descriptor bytes consistent. */
static void az_apply_variable_max(uint16_t mm)
{
    if (!az_variable_max_probe || mm < 80u || mm > 200u) return;
    unsigned steps = ((unsigned)(mm - 80u) * 14u + 60u) / 120u;
    if (UKIYO_AZ_IRIS_PROBE_VARIANT == 1) steps = 14u - steps;
    if (UKIYO_AZ_IRIS_PROBE_VARIANT >= 3) steps = 14u;
    /* 6C-23: step the live maximum to f/8 beyond the wide endpoint,
     * leaving the now-confirmed static dial range unchanged. */
    if (UKIYO_AZ_IRIS_PROBE_VARIANT >= 12 && UKIYO_AZ_IRIS_PROBE_VARIANT <= 13 && mm > 80u) steps = 18u;
    const uint8_t desc = EM_AV_DESC(selector_raw(steps));
    em_msg_05[50] = desc; /* pl[44] */
    em_msg_05[52] = desc; /* pl[46], unknown second aperture */
    em_msg_05[57] = desc; /* pl[51] */
}

uint8_t ukiyo_az_variable_max_probe(void) { return az_variable_max_probe; }
uint8_t ukiyo_az_max_descriptor(void) { return em_msg_05[50]; }
uint16_t ukiyo_az_iris_shift_max(void) { return profile_u16(em_msg_08 + 31u) & 0x0fffu; }
uint16_t ukiyo_az_wire_av_max(void) { return profile_u16(em_msg_08 + 6u); }

void ukiyo_az_manual_reset(void) { az_manual_phase = 0u; }
uint8_t ukiyo_az_manual_active(void)
{
    if (!az_variable_max_probe || UKIYO_AZ_IRIS_PROBE_VARIANT < 14) return 0u;
    return UKIYO_AZ_IRIS_PROBE_VARIANT >= 16 ? 1u : az_manual_phase;
}
uint32_t ukiyo_az_manual_reports(void) { return az_manual_reports; }

void ukiyo_az_manual_prepare_status(void)
{
    if (!az_variable_max_probe || UKIYO_AZ_IRIS_PROBE_VARIANT < 14) return;
    /* 6C-27: hold the absolute report valid from the first status
     * onward, to test whether the body latches it before half-press. */
    const uint8_t active = ukiyo_az_manual_active();
    /* Absolute manual aperture, separate from the virtual drive value.
     * Only main context modifies the outgoing status template. */
    const uint16_t manual_av = UKIYO_AZ_IRIS_PROBE_VARIANT == 17 ? 0x1600u : 0x1455u;
    em_msg_05[23] = active ? EM_LO(manual_av) : 0u;
    em_msg_05[24] = active ? EM_HI(manual_av) : 0u;
    em_msg_05[25] = (uint8_t)((em_msg_05[25] & ~1u) | active);
    if (active) ++az_manual_reports;
}

void ukiyo_az_apply_pending(void)
{
    if (!az_mode) return;
    const uint8_t index = az_pending;
    if (index == az_applied || index < az_lo || index > az_hi) return;
    const uint16_t *map = az_mode == UKIYO_AZ_STANDARD ?
        ukiyo_focal_map_standard : ukiyo_focal_map_telephoto;
    /* 6C-18: move the rated-endpoint match to the second selector
     * position, without changing its index, dwell or 0x06 position. */
    const uint16_t focal = (uint16_t)((az_variable_max_probe &&
        UKIYO_AZ_IRIS_PROBE_VARIANT >= 7 && UKIYO_AZ_IRIS_PROBE_VARIANT <= 9 && map[index] == 85u ?
        75u : map[index]) * 10u);
    /* Only main context writes frame bytes; em_transmit recomputes the
     * checksum. The ISR cannot tear a pair or modify a transmitting frame. */
    az_put_focal(em_msg_05, 30u, focal);
    /* 6C-19: isolate the second live focal word. Keep the first word
     * and both capture pairs identical to the successful variant 7. */
    if (az_variable_max_probe && UKIYO_AZ_IRIS_PROBE_VARIANT == 8 && map[index] == 85u) {
        em_msg_05[32] = EM_LO(850u);
        em_msg_05[33] = EM_HI(850u);
    }
    /* 6C-20: complementary split; change only the first live word
     * relative to variant 7. Both capture pairs stay at 75 mm. */
    if (az_variable_max_probe && UKIYO_AZ_IRIS_PROBE_VARIANT == 9 && map[index] == 85u) {
        em_msg_05[30] = EM_LO(850u);
        em_msg_05[31] = EM_HI(850u);
    }
    az_put_focal(em_msg_28, 10u, focal);
    az_put_focal(em_msg_35, 10u, focal);
    az_apply_variable_max(map[index]);
    az_applied = index;
    ++az_changes;
}

uint8_t ukiyo_az_map(void) { return az_mode; }
uint16_t ukiyo_az_focal_mm(void) { return (uint16_t)(profile_u16(em_msg_05 + 30) / 10u); }
uint16_t ukiyo_az_focal_second_mm(void) { return (uint16_t)(profile_u16(em_msg_05 + 32) / 10u); }
uint16_t ukiyo_az_current_raw(void)
{
    return az_mode && az_applied != AZ_INVALID_INDEX ? (uint16_t)selector_raw(az_applied) : 0u;
}
uint32_t ukiyo_az_changes(void) { return az_changes; }

/* Experimental normalized mechanical position, not a measured encoder.
 * Derived from the applied map index, never the ISR mailbox. The
 * 6C-18 wire focal override deliberately leaves this position unchanged. */
uint16_t ukiyo_az_zoom_position(void)
{
    if (!az_mode || az_lo >= az_hi || az_hi >= UKIYO_FOCAL_MAP_SIZE ||
        az_applied < az_lo || az_applied > az_hi) return 0u;
    /* 6C-16: hold only the experimental Arsat AZ position at the wide
     * endpoint while retaining the actual accepted focal in 0x05/28/35. */
    if (az_variable_max_probe && UKIYO_AZ_IRIS_PROBE_VARIANT == 5) return 0u;
    const uint16_t *map = az_mode == UKIYO_AZ_STANDARD ?
        ukiyo_focal_map_standard : ukiyo_focal_map_telephoto;
    const uint32_t span = (uint32_t)map[az_hi] - map[az_lo];
    const uint32_t offset = (uint32_t)map[az_applied] - map[az_lo];
    return (uint16_t)((offset * 0x4000u + span / 2u) / span);
}

void ukiyo_az_apply_zoom_position(void)
{
    if (!az_mode) return;
    const uint16_t b = ukiyo_az_zoom_position();
    const uint16_t a = (uint16_t)(b + 0x1000u);
    /* 0x06 payload[4..5], [11..12]; frame header is six bytes.
     * Preserve every other MF byte and the optional answer/event tail.
     * Called in main context before normal checksum/transmit processing. */
    em_msg_06[10] = EM_LO(a);
    em_msg_06[11] = EM_HI(a);
    em_msg_06[17] = EM_LO(b);
    em_msg_06[18] = EM_HI(b);
}

uint8_t ukiyo_profile_stage(const uint8_t *image, unsigned size)
{
    if (!ukiyo_profile_validate(image, size)) return 0;
    memcpy(staged_profile, image, UKIYO_PROFILE_SIZE);
    profile_staged = 1;
    return 1;
}

uint8_t ukiyo_profile_load_flash(void)
{
#if defined(UKIYO_PROFILE_FLASH) && UKIYO_PROFILE_FLASH
    if (flash_checked) return flash_loaded;
    flash_checked = 1u;
    /* Explicit staging takes priority. A blank/foreign image fails the magic
     * check immediately; valid images pay the CRC cost only once per reset. */
    if (profile_staged) return 0u;
    uintptr_t start = (uintptr_t)__ukiyo_profile_start__;
    uintptr_t end = (uintptr_t)__ukiyo_profile_end__;
    if (end <= start || end - start != UKIYO_PROFILE_FLASH_SIZE ||
        (start & 255u) != 0u) return 0u;
    flash_loaded = ukiyo_profile_stage(__ukiyo_profile_start__, UKIYO_PROFILE_SIZE);
    return flash_loaded;
#else
    return 0u;
#endif
}

void ukiyo_profile_apply(void)
{
    (void)ukiyo_profile_load_flash();
    const uint8_t *image = profile_staged ? staged_profile : ukiyo_default_profile;
    const uint8_t *p = image + UKIYO_PROFILE_HEADER_SIZE;
    for (unsigned i = 0; i < 7; ++i) {
        memcpy(profile_frames[i].frame, p, profile_frames[i].len);
        p += profile_frames[i].len;
    }
    /* All staged images have already passed validation. Old v1 AZ probes
     * deliberately remain fixed even when their virtual limits match a map. */
    az_mode = profile_u16(image + 4) == 2u ? (uint8_t)profile_u32(image + 12) : UKIYO_AZ_NONE;
    az_changes = 0u;
    az_manual_phase = 0u;
    az_manual_reports = 0u;
    az_variable_max_probe = 0u;
    ukiyo_az_reset_candidate();
    az_lo = az_hi = az_pending = az_applied = AZ_INVALID_INDEX;
    if (az_mode) {
        az_lo = az_index(profile_u16(em_msg_08 + 6));
        az_hi = az_index(profile_u16(em_msg_08 + 8));
        az_pending = az_applied = az_index(profile_u16(em_msg_05 + 6));
        az_variable_max_probe = (uint8_t)(az_mode == UKIYO_AZ_STANDARD &&
            profile_u16(em_msg_08 + 6) == 0x14AAu &&
            profile_u16(em_msg_08 + 8) == 0x1CAAu &&
            profile_focal_bcd(em_msg_08 + 22) == 80 &&
            profile_focal_bcd(em_msg_08 + 24) == 200 &&
            strcmp((const char *)em_msg_3F + 7, "ARSAT M 80-200mm f4.5 [AZ]") == 0);
        if (az_variable_max_probe) {
            /* 0x08 rated endpoint apertures, BCD, and hypothesized AV
             * delta in b12_IrisZmFNoShiftMax. Preserve high nibble and
             * aperture-ring flags. Do not change accepted selector bounds. */
            em_msg_08[26] = UKIYO_AZ_IRIS_PROBE_VARIANT == 1 ? 0x50u : 0x10u;
            em_msg_08[27] = UKIYO_AZ_IRIS_PROBE_VARIANT == 1 ? 0x10u :
                (UKIYO_AZ_IRIS_PROBE_VARIANT >= 10 && UKIYO_AZ_IRIS_PROBE_VARIANT <= 13 ? 0x28u : 0x50u);
            /* 6C-24: enable the hypothesized zoom iris shift limit,
             * using the rated f/1 to f/2.8 AV difference (three stops). */
            const uint16_t shift = UKIYO_AZ_IRIS_PROBE_VARIANT == 13 ? 0x0300u :
                ((UKIYO_AZ_IRIS_PROBE_VARIANT == 2 ||
                  UKIYO_AZ_IRIS_PROBE_VARIANT >= 4) ? 0u :
                 (uint16_t)(selector_raw(14u) - selector_raw(0u)));
            em_msg_08[31] = EM_LO(shift);
            em_msg_08[32] = (uint8_t)((em_msg_08[32] & 0xf0u) | (EM_HI(shift) & 0x0fu));
            /* 6C-17: shift the rated wide focal endpoint only. All
             * accepted focal values (80..200 mm) remain inside the range. */
            if (UKIYO_AZ_IRIS_PROBE_VARIANT >= 6 && UKIYO_AZ_IRIS_PROBE_VARIANT <= 9) {
                em_msg_08[22] = 0x00u;
                em_msg_08[23] = 0x75u;
            }
            /* 6C-22: widen the body-facing init limit only, after the
             * internal map bounds have already been derived from the BIN.
             * Keep the live current aperture and descriptor at f/5. */
            if (UKIYO_AZ_IRIS_PROBE_VARIANT >= 11 && UKIYO_AZ_IRIS_PROBE_VARIANT <= 13) {
                em_msg_08[6] = EM_LO(0x1000u);
                em_msg_08[7] = EM_HI(0x1000u);
            }
            /* 6C-25: keep the actual 80..200 mm map and the f/5 dial
             * limit. The fictitious 79 mm endpoint is never selected.
             * Variant 15 adds the mechanical aperture ring declaration
             * without changing the absolute-report timing. */
            if (UKIYO_AZ_IRIS_PROBE_VARIANT >= 14) {
                em_msg_08[22] = 0x00u;
                em_msg_08[23] = 0x79u;
                em_msg_08[26] = 0x45u;
                em_msg_08[30] |= 0x40u; /* pl[24], manual support */
                if (UKIYO_AZ_IRIS_PROBE_VARIANT >= 15)
                    em_msg_08[30] |= 0x20u; /* pl[24], mechanical ring */
                ukiyo_az_manual_prepare_status();
            }
            const uint16_t sum08 = profile_sum(em_msg_08, EM_LEN_08);
            em_msg_08[EM_LEN_08 - 3u] = EM_LO(sum08);
            em_msg_08[EM_LEN_08 - 2u] = EM_HI(sum08);
            az_apply_variable_max((uint16_t)(profile_u16(em_msg_05 + 30) / 10u));
            const uint16_t sum05 = profile_sum(em_msg_05, EM_LEN_05);
            em_msg_05[EM_LEN_05 - 3u] = EM_LO(sum05);
            em_msg_05[EM_LEN_05 - 2u] = EM_HI(sum05);
        }
    }
    /* These fields belong to the executing firmware, never the profile. */
    em_msg_07[8] = EM_LO(UKIYO_PROTOCOL_U16);
    em_msg_07[9] = EM_HI(UKIYO_PROTOCOL_U16);
    em_msg_07[11] = UKIYO_FIRMWARE_MINOR;
    em_msg_07[12] = UKIYO_FIRMWARE_MAJOR;
    uint16_t sum = profile_sum(em_msg_07, EM_LEN_07);
    em_msg_07[EM_LEN_07 - 3] = EM_LO(sum);
    em_msg_07[EM_LEN_07 - 2] = EM_HI(sum);
}

const struct ea9_packet ea9_packets[EA9_PACKET_COUNT] = {
	{ 0x01, em_msg_01, EM_LEN_01 },
	{ 0x05, em_msg_05, EM_LEN_05 },
	{ 0x06, em_msg_06, EM_LEN_06 },
	{ 0x07, em_msg_07, EM_LEN_07 },
	{ 0x08, em_msg_08, EM_LEN_08 },
	{ 0x09, em_msg_09, EM_LEN_09 },
	{ 0x0b, em_msg_0B, EM_LEN_0B },
	{ 0x0c, em_msg_0C, EM_LEN_0C },
	{ 0x0d, em_msg_0D, EM_LEN_0D },
	{ 0x10, em_msg_10, EM_LEN_10 },
	{ 0x19, em_msg_19, EM_LEN_19 },
	{ 0x1b, em_msg_1B, EM_LEN_1B },
	{ 0x28, em_msg_28, EM_LEN_28 },
	{ 0x34, em_msg_34, EM_LEN_34 },
	{ 0x35, em_msg_35, EM_LEN_35 },
	{ 0x3d, em_msg_3D, EM_LEN_3D },
	{ 0x3f, em_msg_3F, EM_LEN_3F },
};
