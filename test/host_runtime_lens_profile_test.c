#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lens_profile.h"
#include "emount_packets.h"
#include "ukiyo-e-mount/version.h"

static unsigned u16(const uint8_t *p) {
    return p[0] | ((unsigned)p[1] << 8);
}

static void read_image(const char *path, uint8_t *image) {
    FILE *f = fopen(path, "rb");
    assert(f);
    assert(fread(image, 1, UKIYO_PROFILE_SIZE, f) == UKIYO_PROFILE_SIZE);
    assert(fgetc(f) == EOF);
    fclose(f);
}

static void check(unsigned focal, unsigned id, unsigned maximum,
                  unsigned minimum, unsigned now, const char *model) {
    assert(u16(em_msg_05 + 30) == focal && u16(em_msg_05 + 32) == focal);
    assert(u16(em_msg_28 + 10) == focal && u16(em_msg_28 + 12) == focal);
    assert(u16(em_msg_35 + 10) == focal && u16(em_msg_35 + 12) == focal);
    assert(u16(em_msg_05 + 6) == now && u16(em_msg_1B + 6) == now);
    assert(u16(em_msg_08 + 6) == maximum && u16(em_msg_08 + 8) == minimum);
    assert(em_msg_08[24] == 0 && em_msg_08[25] == 0 && em_msg_08[27] == 0);
    assert(u16(em_msg_28 + 15) == 0 && u16(em_msg_35 + 15) == 0);
    assert(u16(em_msg_07 + 15) == id);
    assert(u16(em_msg_07 + 8) == UKIYO_PROTOCOL_U16);
    assert(em_msg_07[11] == UKIYO_FIRMWARE_MINOR);
    assert(em_msg_07[12] == UKIYO_FIRMWARE_MAJOR);
    assert(strcmp((const char *)em_msg_3F + 7, model) == 0);
    unsigned sum = 0;
    for (unsigned i = 1; i < EM_LEN_07 - 3; ++i) sum += em_msg_07[i];
    assert(u16(em_msg_07 + EM_LEN_07 - 3) == (sum & 65535u));
}

static void check_az_focal(unsigned mm) {
    const unsigned focal = mm * 10u;
    assert(ukiyo_az_focal_mm() == mm);
    assert(u16(em_msg_28 + 10) == focal && u16(em_msg_28 + 12) == focal);
    assert(u16(em_msg_35 + 10) == focal && u16(em_msg_35 + 12) == focal);
}
static void check_zoom_position(unsigned expected) {
    uint8_t before[EM_LEN_06];
    memcpy(before, em_msg_06, sizeof(before));
    assert(ukiyo_az_zoom_position() == expected);
    ukiyo_az_apply_zoom_position();
    if (ukiyo_az_map()) {
        assert(u16(em_msg_06 + 10) == expected + 0x1000u);
        assert(u16(em_msg_06 + 17) == expected);
        assert((em_msg_06[12] & 0x10u) != 0u);
        assert((em_msg_06[12] & ~0x10u) == (before[12] & ~0x10u));
        assert((em_msg_06[29] & ~0x40u) == (before[29] & ~0x40u));
        for (unsigned i = 0; i < sizeof(before); ++i)
            if (i != 10u && i != 11u && i != 12u && i != 17u && i != 18u && i != 29u)
                assert(before[i] == em_msg_06[i]);
    } else {
        assert(memcmp(before, em_msg_06, sizeof(before)) == 0);
    }
}
static void stable(uint16_t raw, uint32_t start) {
    for (unsigned i = 0; i <= 5; ++i)
        ukiyo_az_observe(raw, raw, 0x1Cu, start + i * 40u);
}

int main(int argc, char **argv) {
    uint8_t image[UKIYO_PROFILE_SIZE], snapshot[EM_LEN_01];
    memcpy(snapshot, em_msg_01, sizeof(snapshot));
    if (argc == 3 && strcmp(argv[1], "--legacy-az") == 0) {
        read_image(argv[2], image);
        assert(ukiyo_profile_stage(image, sizeof(image)));
        ukiyo_profile_apply();
        assert(ukiyo_az_map() == UKIYO_AZ_NONE);
        stable(0x1CAAu, 0u);
        ukiyo_az_release(0x1CAAu);
        ukiyo_az_apply_pending();
        check_az_focal(80u);
        check_zoom_position(0u);
        puts("LEGACY_AZ_FIXED=PASS");
        return 0;
    }
    if (argc == 9 && strcmp(argv[1], "--az") == 0) {
        read_image(argv[2], image);
        assert(ukiyo_profile_stage(image, sizeof(image)));
        ukiyo_profile_apply();
        const unsigned tag = (unsigned)strtoul(argv[3], NULL, 10);
        const uint16_t lo = (uint16_t)strtoul(argv[4], NULL, 10);
        const uint16_t hi = (uint16_t)strtoul(argv[5], NULL, 10);
        const uint16_t mid = (uint16_t)strtoul(argv[6], NULL, 10);
        const unsigned mid_mm = (unsigned)strtoul(argv[7], NULL, 10);
        const unsigned max_mm = (unsigned)strtoul(argv[8], NULL, 10);
        const unsigned initial_mm = ukiyo_az_focal_mm();
        assert(ukiyo_az_map() == tag && ukiyo_az_current_raw() == lo);
#ifdef UKIYO_AZ_LENS_ID_PROBE
        assert(ukiyo_wire_lens_id() == UKIYO_AZ_LENS_ID_PROBE);
#else
        assert(ukiyo_wire_lens_id() == 0u);
#endif
        assert(ukiyo_az_changes() == 0u);
        check_zoom_position(0u);
        const unsigned mid_position = ((mid_mm - initial_mm) * 16384u +
            (max_mm - initial_mm) / 2u) / (max_mm - initial_mm);
        /* Reject initialization, unequal fields, ramp values and range violations. */
        for (unsigned i = 0; i <= 5; ++i) {
            ukiyo_az_observe(hi, hi, 0x94u, i * 40u);
            ukiyo_az_observe(hi, lo, 0x1Cu, i * 40u);
        }
        stable((uint16_t)(hi - 1u), 300u);
        stable((uint16_t)(lo - 1u), 600u);
        ukiyo_az_apply_pending();
        check_az_focal(initial_mm);
        /* A solitary sample, then a long gap, cannot satisfy the dwell. */
        ukiyo_az_observe(mid, mid, 0x1Cu, 1000u);
        ukiyo_az_observe(mid, mid, 0x1Cu, 1400u);
        ukiyo_az_apply_pending();
        check_az_focal(initial_mm);
        ukiyo_az_reset_candidate();
        stable(mid, 1500u);
        check_az_focal(initial_mm); /* ISR does not touch TX templates */
        ukiyo_az_apply_pending();
        check_az_focal(mid_mm);
        /* Pulse lasts exactly 16 periodic status updates. With timing on,
         * the first two retain the old live focal and position; the third
         * advances position before focal. Capture metadata is already exact. */
        const uint8_t flags_other = em_msg_05[28] & (uint8_t)~0x40u;
        for (unsigned i = 0; i < 16u; ++i) {
            ukiyo_az_apply_motion_status();
            assert(em_msg_05[28] == (flags_other | 0x40u));
            if (ukiyo_az_timing_probe() && i < 2u) {
                assert(ukiyo_az_live_focal_raw() == initial_mm * 10u);
                assert(ukiyo_az_zoom_position() == 0u);
            }
            if (ukiyo_az_timing_probe() && i == 2u) {
                assert(ukiyo_az_live_focal_raw() == initial_mm * 10u);
                assert(ukiyo_az_zoom_position() > 0u);
            }
        }
        assert(ukiyo_az_live_focal_raw() == mid_mm * 10u);
        check_zoom_position(mid_position);
        ukiyo_az_apply_motion_status();
        assert(em_msg_05[28] == flags_other);
        /* Phase follows 0x03 cycle boundaries, not arbitrary status calls. */
        ukiyo_az_reset_status();
        ukiyo_az_apply_zoom_position();
        assert((em_msg_06[29] & 0x40u) == 0u);
        ukiyo_az_observe_cycle(3u, 1u);
        ukiyo_az_apply_zoom_position();
        assert((em_msg_06[29] & 0x40u) == 0u);
        ukiyo_az_observe_cycle(3u, 0u);
        ukiyo_az_apply_zoom_position();
        assert((em_msg_06[29] & 0x40u) != 0u);
        ukiyo_az_observe_cycle(3u, 0u);
        ukiyo_az_apply_zoom_position();
        assert((em_msg_06[29] & 0x40u) == 0u);
        ukiyo_az_observe_cycle(1u, 0u);
        ukiyo_az_apply_zoom_position();
        assert((em_msg_06[29] & 0x40u) == 0u);
        ukiyo_az_observe_cycle(1u, 0u);
        ukiyo_az_apply_zoom_position();
        assert((em_msg_06[29] & 0x40u) != 0u);
        assert(ukiyo_az_current_raw() == mid && ukiyo_az_changes() == 1u);
        /* Reset on short wake preserves the last applied focal but clears dwell. */
        ukiyo_az_observe(hi, hi, 0x1Cu, 1800u);
        ukiyo_az_reset_candidate();
        ukiyo_az_observe(hi, hi, 0x1Cu, 2000u);
        ukiyo_az_apply_pending();
        check_az_focal(mid_mm);
        /* A valid release synchronizes immediately, without requiring USB. */
        ukiyo_az_release(hi);
        ukiyo_az_apply_pending();
        check_az_focal(max_mm);
        assert(ukiyo_az_live_focal_raw() == max_mm * 10u);
        check_zoom_position(0x4000u);
        assert(ukiyo_az_current_raw() == hi && ukiyo_az_changes() == 2u);
        ukiyo_az_release((uint16_t)(hi + 1u));
        ukiyo_az_apply_pending();
        check_az_focal(max_mm);
        /* Timer wrap and repeated identical values. */
        ukiyo_az_reset_candidate();
        stable(lo, 0xffffff80u);
        ukiyo_az_apply_pending();
        check_az_focal(initial_mm);
        for (unsigned i = 0; i < 16u; ++i) ukiyo_az_apply_motion_status();
        assert(ukiyo_az_live_focal_raw() == initial_mm * 10u);
        assert(ukiyo_az_changes() == 3u);
        stable(lo, 400u);
        ukiyo_az_apply_pending();
        assert(ukiyo_az_changes() == 3u);
        assert(u16(em_msg_05 + 6) == lo && u16(em_msg_1B + 6) == lo);
        assert(u16(em_msg_08 + 6) == lo && u16(em_msg_08 + 8) == hi);
        check_zoom_position(0u);
        assert(memcmp(snapshot, em_msg_01, sizeof(snapshot)) == 0);
        ukiyo_profile_apply();
        check_az_focal(initial_mm);
        assert(ukiyo_az_changes() == 0u);
        read_image("profiles/helios-44m-4.bin", image);
        assert(ukiyo_profile_stage(image, sizeof(image)));
        ukiyo_profile_apply();
        assert(ukiyo_az_map() == UKIYO_AZ_NONE);
        assert(ukiyo_wire_lens_id() == 0u);
        stable(hi, 1000u);
        ukiyo_az_release(hi);
        ukiyo_az_apply_pending();
        check_az_focal(58u);
        const uint8_t prime_flags = em_msg_05[28];
        ukiyo_az_observe_cycle(2u, 0u);
        ukiyo_az_apply_motion_status();
        assert(em_msg_05[28] == prime_flags);
        check_zoom_position(0u);
        puts("AZ_DYNAMIC=PASS");
        return 0;
    }
    if (argc == 6 && strcmp(argv[1], "--arsat") == 0) {
        read_image(argv[2], image);
        assert(ukiyo_profile_validate(image, sizeof(image)));
        assert(ukiyo_profile_stage(image, sizeof(image)));
        ukiyo_profile_apply();
        unsigned focal = (unsigned)strtoul(argv[3], NULL, 10);
        unsigned maximum = (unsigned)strtoul(argv[4], NULL, 10);
        unsigned minimum = (unsigned)strtoul(argv[5], NULL, 10);
        assert(u16(em_msg_05 + 30) == focal && u16(em_msg_05 + 32) == focal);
        assert(u16(em_msg_28 + 10) == focal && u16(em_msg_28 + 12) == focal);
        assert(u16(em_msg_35 + 10) == focal && u16(em_msg_35 + 12) == focal);
        assert(em_msg_08[22] == 0x00 && em_msg_08[23] == 0x80);
        assert(em_msg_08[24] == 0x02 && em_msg_08[25] == 0x00);
        assert(em_msg_08[26] == 0x45 && em_msg_08[27] == 0x45);
        assert(u16(em_msg_08 + 6) == maximum && u16(em_msg_08 + 8) == minimum);
        assert(u16(em_msg_05 + 6) == maximum && u16(em_msg_1B + 6) == maximum);
        assert(strcmp((const char *)em_msg_3F + 7, "ARSAT M 80-200mm f4.5 [DZ]") == 0);
        assert(memcmp(snapshot, em_msg_01, sizeof(snapshot)) == 0);
        assert(ukiyo_az_map() == UKIYO_AZ_NONE);
        stable(0x1CAAu, 0u);
        ukiyo_az_release(0x1CAAu);
        ukiyo_az_apply_pending();
        check_az_focal(focal / 10u);
        check_zoom_position(0u);
        puts("ARSAT_PROFILE=PASS");
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--aperture-probe") == 0) {
        read_image(argv[2], image);
        assert(ukiyo_profile_validate(image, sizeof(image)));
        assert(ukiyo_profile_stage(image, sizeof(image)));
        ukiyo_profile_apply();
        assert(u16(em_msg_08 + 6) == 0x14AAu && u16(em_msg_08 + 8) == 0x1CAAu);
        assert(em_msg_08[26] == 0x50u && em_msg_08[27] == 0x50u);
        assert(u16(em_msg_05 + 6) == 0x14AAu && u16(em_msg_1B + 6) == 0x14AAu);
        assert(em_msg_05[50] == 45u && em_msg_05[52] == 45u &&
               em_msg_05[57] == 45u && em_msg_05[58] == 109u);
        assert(u16(em_msg_05 + 30) == 800u && u16(em_msg_28 + 10) == 800u &&
               u16(em_msg_35 + 10) == 800u);
        assert(strcmp((const char *)em_msg_3F + 7, "ARSAT M 80-200mm f4.5 [AZ]") == 0);
        puts("APERTURE_PROBE=PASS");
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--catalog") == 0) {
        for (int i = 2; i < argc; ++i) {
            read_image(argv[i], image);
            assert(ukiyo_profile_validate(image, sizeof(image)));
            assert(ukiyo_profile_stage(image, sizeof(image)));
            ukiyo_profile_apply();
            assert(memcmp(snapshot, em_msg_01, sizeof(snapshot)) == 0);
        }
        printf("CATALOG_PROFILES_VALIDATED=%d\n", argc - 2);
        return 0;
    }
    ukiyo_profile_apply();
    check(580, 0, 0x1200, 0x1800, 0x1200, "HELIOS 44M-4 58mm f2");
    read_image("profiles/helios-44m-4.bin", image);
    assert(ukiyo_profile_validate(image, sizeof(image)));
    assert(ukiyo_profile_stage(image, sizeof(image)));
    ukiyo_profile_apply();
    check(580, 0, 0x1200, 0x1800, 0x1200, "HELIOS 44M-4 58mm f2");

    assert(!ukiyo_profile_stage(image, sizeof(image) - 1));
    assert(!ukiyo_profile_stage(NULL, sizeof(image)));
    image[40] ^= 1;
    assert(!ukiyo_profile_stage(image, sizeof(image)));
    ukiyo_profile_apply();
    check(580, 0, 0x1200, 0x1800, 0x1200, "HELIOS 44M-4 58mm f2");

    if (argc >= 3) {
        read_image(argv[1], image);
        assert(ukiyo_profile_stage(image, sizeof(image)));
        assert(u16(em_msg_05 + 30) == 580); /* staging is non-mutating */
        ukiyo_profile_apply();
        check(1350, 42, 0x1300, 0x1800, 0x1400, "Test 135mm");
        assert(em_msg_08[22] == 0x01 && em_msg_08[23] == 0x35);
        read_image(argv[2], image);
        assert(ukiyo_profile_stage(image, sizeof(image)));
        ukiyo_profile_apply();
        check(350, 0, 0x1200, 0x1800, 0x1200, "35mm");
        assert(em_msg_3F[12] == 0);
    }
    for (int i = 3; i < argc; ++i) {
        read_image(argv[i], image);
        assert(!ukiyo_profile_stage(image, sizeof(image)));
        ukiyo_profile_apply();
        check(350, 0, 0x1200, 0x1800, 0x1200, "35mm");
    }
    assert(memcmp(snapshot, em_msg_01, sizeof(snapshot)) == 0);
    puts("RUNTIME_PROFILE=PASS");
    return 0;
}
