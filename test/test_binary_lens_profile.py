"""End-to-end generator and real C packet loader regression."""
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from prepare_lens_profiles import CONFIG, load_profile, load_catalog
from generate_lens_profile import build_profile, av

@unittest.skipUnless(shutil.which('cc'), 'Native C compiler unavailable')
class BinaryProfileTests(unittest.TestCase):
    def test_generator_and_loader(self):
        # Use exact AV-equivalent f-numbers for the C fixture.
        p = load_profile(CONFIG)
        def fixture(mm, model, lens_id, maximum, now):
            return build_profile(dict(p, focal_length_min_mm=mm,
                focal_length_max_mm=mm, focal_length_default_mm=mm,
                lens_model=model, sony_lens_id=lens_id,
                aperture_max_f=maximum, aperture_max_tele_f=maximum,
                aperture_now_f=now))
        first = fixture(135, 'Test 135mm', 42, 2 ** 1.5, 4)
        second = fixture(35, '35mm', 0, 2, 2)
        with tempfile.TemporaryDirectory() as tmp:
            tmp = pathlib.Path(tmp)
            exe = tmp / 'test'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra',
                            '-Iinclude', '-Iinclude/emount',
                            'src/emount/emount_packets.c',
                            'test/host_runtime_lens_profile_test.c',
                            '-o', str(exe)], cwd=ROOT, check=True)
            paths = []
            for name, data in [('135', first), ('35', second)]:
                path = tmp / (name + '.bin')
                path.write_bytes(data)
                paths.append(str(path))
            # Repair both checksums after corrupting semantic fields: the
            # loader must reject them even when CRC is correct.
            for name, start, length, offset, value in (
                ('wrong-id', 16, 105, 5, 6),
                ('missing-tele-aperture', 16 + 148, 210, 25, 0x85),
                ('invalid-bcd', 16 + 148, 210, 23, 0xfa),
                ('reversed-range', 16 + 148, 210, 25, 0x20),
                ('prime-tele-aperture', 16 + 148, 210, 27, 0x20),
                ('identity', 16 + 105, 43, 11, 99),
                ('focal-mismatch', 16 + 377, 44, 10, 1),
            ):
                invalid = bytearray(second)
                invalid[start + offset] = value
                struct.pack_into('<H', invalid, start + length - 3,
                                 sum(invalid[start + 1:start + length - 3]) & 0xffff)
                struct.pack_into('<I', invalid, 8, zlib.crc32(invalid[16:]))
                path = tmp / (name + '.bin')
                path.write_bytes(invalid)
                paths.append(str(path))
            subprocess.run([str(exe), *paths], cwd=ROOT, check=True)
            catalog = load_catalog()
            profiles = [str(CONFIG.parent / (p['profile_id'] + '.bin'))
                        for p in catalog.values()]
            subprocess.run([str(exe), '--catalog', *profiles], cwd=ROOT, check=True)
            probe = CONFIG.parent / 'arsat-m-80-200-4-5-aperture.bin'
            subprocess.run([str(exe), '--aperture-probe', str(probe)], cwd=ROOT, check=True)
            # Recompute checksums to exercise semantic rejection, not CRC rejection.
            for name, offset, value in (
                ('probe-wrong-low', 16 + 148 + 6, 1),
                ('probe-wrong-high', 16 + 148 + 8, 0xAB),
                ('probe-invalid-nameplate', 16 + 148 + 26, 0x4a),
                ('probe-wide-narrower-than-tele', 16 + 148 + 26, 0x56),
                ('probe-wrong-tele-nameplate', 16 + 148 + 27, 0x45),
                ('probe-wrong-wide-endpoint', 16 + 148 + 23, 0x78),
                ('probe-wrong-desc', 16 + 50, 1),
            ):
                invalid = bytearray(probe.read_bytes())
                invalid[offset] = value
                start, length = (16, 105) if offset < 16 + 105 else (16 + 148, 210)
                struct.pack_into('<H', invalid, start + length - 3,
                                 sum(invalid[start + 1:start + length - 3]) & 0xffff)
                struct.pack_into('<I', invalid, 8, zlib.crc32(invalid[12:]))
                path = tmp / (name + '.bin')
                path.write_bytes(invalid)
                paths.append(str(path))
            # Explicit map metadata is checked even with a valid CRC.
            for tag in (0, 2, 3, 0x10001):
                invalid = bytearray(probe.read_bytes())
                struct.pack_into('<I', invalid, 12, tag)
                struct.pack_into('<I', invalid, 8, zlib.crc32(invalid[12:]))
                path = tmp / f'bad-map-{tag}.bin'
                path.write_bytes(invalid)
                paths.append(str(path))
            invalid = bytearray(probe.read_bytes())
            invalid[12] ^= 3  # map change without CRC repair
            path = tmp / 'map-crc.bin'
            path.write_bytes(invalid)
            paths.append(str(path))
            # Reconstruct the previous v2 image, then the legacy v1 probe.
            legacy = bytearray(probe.read_bytes())
            start, length = 164, 210
            legacy[start + 23] = 0x80
            legacy[start + 26] = 0x50
            struct.pack_into('<H', legacy, start + length - 3,
                             sum(legacy[start + 1:start + length - 3]) & 0xffff)
            struct.pack_into('<I', legacy, 8, zlib.crc32(legacy[12:]))
            path = tmp / 'previous-v2.bin'
            path.write_bytes(legacy)
            subprocess.run([str(exe), '--az', str(path),
                            *map(str, (1, 0x14AA, 0x1CAA, 0x1855, 135, 200))], cwd=ROOT, check=True)
            struct.pack_into('<H', legacy, 4, 1)
            struct.pack_into('<I', legacy, 12, 0)
            struct.pack_into('<I', legacy, 8, zlib.crc32(legacy[16:]))
            path = tmp / 'legacy-az.bin'
            path.write_bytes(legacy)
            subprocess.run([str(exe), '--legacy-az', str(path)], cwd=ROOT, check=True)
            for key, tag, low, high, mid, mid_mm, max_mm in (
                ('arsat-m-80-200-4-5-aperture', 1, 0x14AA, 0x1CAA, 0x1855, 135, 200),
                ('sigma-21-35-3-5-4-2-aperture-test', 1, 0x1055, 0x1200, 0x1100, 25, 35),
                ('asahi-smc-takumar-135-600-6-7-aperture-test', 2, 0x14AA, 0x1D00, 0x18AA, 280, 600),
            ):
                path = CONFIG.parent / (key + '.bin')
                subprocess.run([str(exe), '--az', str(path), *map(str, (tag, low, high, mid, mid_mm, max_mm))], cwd=ROOT, check=True)
            # New first standard-map position, exercised without adding a catalog BIN.
            sirius = dict(catalog['sigma-21-35-3-5-4-2-aperture-test'],
                          profile_id='sirius-18-28-test-fixture',
                          lens_model='SIRIUS 18-28mm f4-4.5 [AZ TEST]',
                          focal_length_min_mm=18, focal_length_max_mm=28,
                          focal_length_default_mm=18, aperture_max_f=4.0,
                          aperture_max_tele_f=4.5, aperture_min_f=22.0,
                          aperture_now_f=4.0)
            path = tmp / 'sirius-wide-edge.bin'
            path.write_bytes(build_profile(sirius))
            subprocess.run([str(exe), '--az', str(path),
                            *map(str, (1, 0x1000, 0x1155, 0x10AA, 24, 28))], cwd=ROOT, check=True)
            arsat = catalog['arsat-m-80-200-4-5']
            for mm in (80, 135, 200):
                zoom = build_profile(dict(arsat, focal_length_default_mm=mm))
                path = tmp / f'arsat-{mm}.bin'
                path.write_bytes(zoom)
                subprocess.run([str(exe), '--arsat', str(path), str(mm * 10),
                                str(av(4.5)), str(av(22))], cwd=ROOT, check=True)
            for name, offset, value in (
                ('outside-range', 23, 0x90),
                ('bad-tele-bcd', 24, 0x2a),
                ('variable-tele', 27, 0x56),
            ):
                invalid = bytearray(build_profile(arsat))
                start, length = 16 + 148, 210
                invalid[start + offset] = value
                struct.pack_into('<H', invalid, start + length - 3,
                                 sum(invalid[start + 1:start + length - 3]) & 0xffff)
                struct.pack_into('<I', invalid, 8, zlib.crc32(invalid[16:]))
                path = tmp / (name + '.bin')
                path.write_bytes(invalid)
                paths.append(str(path))
            subprocess.run([str(exe), *paths], cwd=ROOT, check=True)
