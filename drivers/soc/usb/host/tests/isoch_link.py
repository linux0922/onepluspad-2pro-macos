# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Run the actual post-link writer on two synthetic, independently placed segments."""
import hashlib
import json
from pathlib import Path
import runpy
import struct
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

tool = runpy.run_path(str(Path(__file__).resolve().parents[1] / 'tooling/k27/xhci-abi.py'))
base = 0xfffffff000000000


class Collection:
    def __init__(self, data):
        self.data = data

    def macho(self, bundle):
        offset, size = {'com.apple.driver.usb.AppleUSBXHCI': (0x100, 0x24b00),
                        'org.erhai.driver.Sm8750XhciHost': (0x10, 0x24)}[bundle]
        return {'segments': [dict(name='__TEXT_EXEC', va=base + offset, size=size, filesize=size)]}

    def file_offset(self, va, size):
        return va - base


class IsochLink(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / 'fixture.bin'
        self.symbol = self.path.with_suffix('.natives.json')
        self.stub(0x20)
        data = bytearray(0x24c00)
        struct.pack_into('<5I', data, 0x20, *(0xd4200000,) * 5)
        struct.pack_into('<I', data, 0x24b28, 0x14000019)
        self.path.write_bytes(data)
        self.abi = {'interrupter_routing': {'text_sha256': hashlib.sha256(data[0x100:]).hexdigest()}}

    def stub(self, offset):
        self.symbol.write_text(json.dumps({'_erhai_evo4_ir0_scavenge_trampoline': base + offset}))

    def link(self):
        with patch.dict(sys.modules, fileset_kc=SimpleNamespace(Kernelcache=Collection)):
            tool['link_isoch'](self.abi, self.path)

    def refused(self):
        before = self.path.read_bytes()
        with self.assertRaises(tool['Refused']):
            self.link()
        self.assertEqual(self.path.read_bytes(), before)

    def test_link_once(self):
        expected = bytearray(self.path.read_bytes())
        # GNU as: b 0x20 from 0x24b28. At 0x20 skip to 0x30 on nonzero w19
        # or x22, pass x21, call 0x24ba8 and return to 0x24b8c.
        struct.pack_into('<I', expected, 0x24b28, 0x17ff6d3e)
        struct.pack_into('<5I', expected, 0x20, 0x35000093, 0xb5000076, 0xaa1503e0, 0x940092df, 0x140092d7)
        self.link()
        self.assertTrue(self.path.read_bytes() == expected)
        self.refused()

    def test_refuse_before_write(self):
        self.stub(0x24)  # Last instruction outside host text.
        self.refused()
        self.stub(0x20)
        for offset in (0x20, 0x100):
            data = self.path.read_bytes()
            self.path.write_bytes(data[:offset] + bytes([data[offset] ^ 1]) + data[offset + 1:])
            self.refused()
            self.path.write_bytes(data)


if __name__ == '__main__':
    unittest.main()
