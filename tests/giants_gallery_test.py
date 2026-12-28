"""Synthetic archive tests for the handheld reader. Run with Python 3 and NumPy."""
import lzma
import struct
import sys
import tempfile
import unittest
from pathlib import Path
import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(root/"tools/gallery"), str(root/"lib/forge/tools/shaders")]
from disc import Disc, LZ
from giants_animation import decode, evaluate, Rotation


class Animation(unittest.TestCase):
    def test_static_and_block_boundary(self):
        first = struct.pack("<4Bf8x", 69, 1, 0, 0, 2)
        second = struct.pack("<4Bf8x", 69, 1, 0, 0, 9)
        pose = decode(first+second, 1, 2, 5, 3)
        np.testing.assert_array_equal(pose[:, 0, 0], [2, 2, 9, 9, 9])
        np.testing.assert_array_equal(pose[0, 0, 4:11], [0, 0, 0, 1, 1, 1, 1])

    def test_quaternion_and_linear_spline(self):
        packed = sum(2047 << (12*i) for i in range(3)) | 3 << 36
        data = bytes([69, 0, 8, 0]) + packed.to_bytes(5, "little")
        q = decode(data, 1, 1, 2, 256)[:, 0, 4:8]
        np.testing.assert_allclose(Rotation.from_quat(q).as_matrix()[0], np.eye(3))
        y = evaluate(np.array([[1.], [5.]]), 1, np.array([0.,0.,2.,2.]), np.arange(3))
        np.testing.assert_allclose(y[:, 0], [1,3,5])

    def test_malformed_tracks(self):
        with self.assertRaises(ValueError):
            decode(bytes(4), 1, 1, 1, 256)
        with self.assertRaises(ValueError):
            decode(bytes(4), 1, 1, 10000000, 256)


class Archives(unittest.TestCase):
    def test_read_chunks_and_truncation(self):
        with tempfile.TemporaryFile() as handle:
            disc = Disc.__new__(Disc)
            disc.stream = handle
            expected = bytes(range(256))*128
            packed = lzma.compress(expected, format=lzma.FORMAT_RAW, filters=LZ)
            record = struct.pack("<H", len(packed))+bytes.fromhex("5d00800000")+packed
            record += bytes(-len(record) % 256) + b"unaltered"
            handle.write(record)
            disc.length = len(record)
            self.assertEqual(disc.entry(0, len(expected)+9, 0, disc.length), expected+b"unaltered")
            with self.assertRaises(ValueError):
                disc.entry(0, len(expected)+9, 0, disc.length-1)
            with self.assertRaises(ValueError):
                disc.entry(0, disc.length+1, 0xffffffff, disc.length)


if __name__ == "__main__":
    unittest.main()
