#!/usr/bin/env python3
"""Tests for txp_pack.py: a packed file passes the check, a broken one is refused with its reason.

    python3 tools/test_txp_pack.py
"""

import hashlib
import json
import pathlib
import struct
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import txp_pack  # noqa: E402

COMMIT = "0123456789abcdef0123456789abcdef01234567"
VALUES = json.loads((pathlib.Path(__file__).resolve().parent / "txp_prkl.json").read_text())


def make_app(size=1000):
    """A .app file: header { load, length, run }, the application padded to 4 bytes."""
    payload = (b"Git hash:   " + COMMIT[:8].encode() + b"\n" + bytes(range(256)) * 8)[:size]
    padded = payload + b"\xff" * (-len(payload) % 4)
    return struct.pack("<III", 0x30000, len(payload), 0x30000) + padded


def repack(manifest, app):
    """A .txp with the given manifest and application, whatever they say."""
    text = json.dumps(manifest, sort_keys=True, separators=(",", ":")).encode()
    body = struct.pack("<II", 1, len(text)) + text + struct.pack("<II", 3, len(app)) + app
    return b"TRXTXP01" + struct.pack("<I", len(body)) + body


class TxpPackTest(unittest.TestCase):
    def setUp(self):
        self.data = txp_pack.build(make_app(), VALUES, "1.2.1s2p20", COMMIT)
        self.manifest, self.text, self.app, problems = txp_pack.parse(self.data)
        self.assertEqual(problems, [])

    def refused(self, data, reason):
        try:
            problems = txp_pack.parse(data)[3]
        except txp_pack.TxpError as error:
            problems = [str(error)]
        self.assertTrue(any(reason in problem for problem in problems), problems)

    def test_layout(self):
        self.assertEqual(self.data[:8], b"TRXTXP01")
        self.assertEqual(struct.unpack_from("<I", self.data, 8)[0], len(self.data) - 12)
        self.assertEqual(struct.unpack_from("<II", self.data, 12), (1, len(self.text)))
        self.assertEqual(struct.unpack_from("<II", self.data, 20 + len(self.text)), (3, len(self.app)))
        self.assertEqual(self.data[28 + len(self.text):], self.app)

    def test_manifest(self):
        m = self.manifest
        self.assertEqual(sorted(m), sorted(txp_pack.MANIFEST_KEYS))
        self.assertNotIn("esp_sha256", m)
        self.assertEqual((m["app_load"], m["app_entry"], m["format"]), (196608, 196608, 1))
        self.assertEqual(m["app_size"], 1000)
        self.assertEqual(m["app_sha256"], hashlib.sha256(make_app()[12:]).hexdigest())
        self.assertEqual(m["app_commit"], COMMIT)
        self.assertEqual(self.text, json.dumps(m, sort_keys=True, separators=(",", ":")).encode())

    def test_application_is_the_app_without_its_header(self):
        self.assertEqual(self.app, make_app()[12:])
        # 998 bytes are held padded to 1000, as the .app holds them
        self.assertEqual(txp_pack.parse(txp_pack.build(make_app(998), VALUES, "1", COMMIT))[0]["app_size"], 1000)

    def test_pack_refuses(self):
        other = "f" * 40
        for app, values, commit, reason in (
            (make_app(), VALUES, other, "does not carry commit"),
            (make_app(), VALUES, "0123456", "not a full git commit"),
            (struct.pack("<I", 0x20000) + make_app()[4:], VALUES, COMMIT, "loads at"),
            (make_app() + b"\0\0\0\0", VALUES, COMMIT, "its header says"),
            (make_app(), dict(VALUES, bits=[]), COMMIT, "no 'bits' entry"),
            (make_app(), dict(VALUES, esp_sha256="00"), COMMIT, "does not take"),
            (make_app(), {k: v for k, v in VALUES.items() if k != "author"}, COMMIT, "'author' is missing"),
        ):
            with self.assertRaises(txp_pack.TxpError) as caught:
                txp_pack.build(app, values, "1.2.1s2p20", commit)
            self.assertIn(reason, str(caught.exception))

    def test_check_refuses_a_broken_file(self):
        d, m, app = self.data, self.manifest, self.app
        self.refused(b"TRXCOR01" + d[8:], "wrong magic")
        self.refused(d[:-1], "bytes follow")
        self.refused(d + b"\0", "bytes follow")
        self.refused(d[:8] + struct.pack("<I", len(d) - 12 + 8) + d[12:] + struct.pack("<II", 3, 0), "each once")
        flipped = bytearray(d)
        flipped[-5] ^= 1
        self.refused(bytes(flipped), "'app_sha256' is")
        self.refused(repack(dict(m, app_size=m["app_size"] + 4), app), "'app_size' is")
        self.refused(repack(dict(m, app_load=0x20000), app), "'app_load' is")
        self.refused(repack(dict(m, app_entry=0x30004), app), "'app_entry' is")
        self.refused(repack(dict(m, format=2), app), "format 2")
        self.refused(repack(dict(m, bits=[]), app), "no 'bits' entry")
        self.refused(repack(dict(m, bits=[{"idcode": "0362C093", "sha256": "0" * 64}]), app), "idcode")
        self.refused(repack(dict(m, esp_sha256="0" * 64), app), "unknown key")
        self.refused(repack({k: v for k, v in m.items() if k != "base"}, app), "'base' is missing")
        big = b"\0" * (txp_pack.APP_MAX + 4)
        self.refused(repack(dict(m, app_size=len(big), app_sha256=hashlib.sha256(big).hexdigest()), big), "'app_size'")
        text = json.dumps(m, indent=1).encode()
        body = struct.pack("<II", 1, len(text)) + text + struct.pack("<II", 3, len(app)) + app
        self.refused(b"TRXTXP01" + struct.pack("<I", len(body)) + body, "not compact JSON")


if __name__ == "__main__":
    unittest.main()
