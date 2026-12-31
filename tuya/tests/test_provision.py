"""Offline tests. No serial or real credentials."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools'))
import provision as p


class Provisioning(unittest.TestCase):
    def setUp(self):
        self.data = p.image("P"*16, "U"*20, "K"*32)
        directory = root / 'images'
        if not directory.exists():
            directory = root / 'firmware/build'
        self.flash = {0x8000: (directory / "partition_table/partition-table.bin").read_bytes(),
                      0x10000: (directory / "airbridge_tuya.bin").read_bytes()[:112],
                      p.KEYS: b"\xff"*p.SIZE, p.CLOUD: b"\xff"*p.CLOUD_SIZE}
        read = patch.object(p.esptool, "read_flash", side_effect=lambda _, a, n, **kw: self.flash[a][:n])
        write = patch.object(p.esptool, "write_flash", side_effect=lambda _, entries, **kw: self.flash.update(entries))
        read.start()
        self.write = write.start()
        self.addCleanup(read.stop)
        self.addCleanup(write.stop)

    def test_identity(self):
        p.check_board(None)
        for a in (0x8000, 0x10000):
            initial = self.flash[a]
            self.flash[a] = b"\xff"*len(initial)
            with self.assertRaises(p.Refused):
                p.check_board(None)
            self.flash[a] = initial
        self.write.assert_not_called()

    def test_strings(self):
        for length in (16, 20):
            data = p.image("P"*16, "U"*length, "K"*32)
            self.assertEqual(len(data), 0x6000)
            for name, field in ((b"pid", b"P"*16), (b"uuid", b"U"*length), (b"authkey", b"K"*32)):
                i = data.index(name+b"\0") - 8
                self.assertEqual(data[i:i+2], b"\x01\x21")
                self.assertEqual(data[i+32:i+33+len(field)], field+b"\0")
        for pid, uuid, key in (("P"*15, "U"*20, "K"*32), ("P"*16, "U"*19, "K"*32),
                               ("P"*16, "U"*16, "K"*31), ("P"*16, "U"*16, "K"*31+"\n")):
            with self.assertRaises(p.Refused):
                p.image(pid, uuid, key)

    def test_write_once(self):
        self.flash[p.KEYS] = b"\xfe\xff\xff\xff"+bytes(28)+b"\xff"*(p.SIZE-32)
        self.assertTrue(p.provision(None, self.data))
        self.assertFalse(p.provision(None, self.data))
        self.assertEqual(self.write.call_count, 1)
        self.assertEqual(self.write.call_args.args[1], [(p.KEYS, self.data)])

    def test_protected(self):
        self.flash[p.KEYS] = p.image("P"*16, "U"*16, "K"*32)
        with self.assertRaises(p.Refused):
            p.provision(None, self.data)
        self.flash[p.CLOUD] = bytes(p.CLOUD_SIZE)
        with self.assertRaises(p.Refused):
            p.provision(None, self.data, replace=True)
        self.write.assert_not_called()

    def test_verify_failed(self):
        self.write.side_effect = None
        with self.assertRaisesRegex(p.Refused, "回读"):
            p.provision(None, self.data)


if __name__ == "__main__":
    unittest.main()
