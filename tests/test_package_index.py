import struct
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools/asset'))
from inspect_package import index_package


def package(name=b'a.car', offset=292, packed=4):
    return struct.pack('>8s4I', b'R3Dl1n3\0', 1, 0, 0, 0) + struct.pack('>III256s', offset, 0, packed, name) + b'\1\0\0\0'


class PackageIndexTests(unittest.TestCase):
    def test_valid(self):
        self.assertEqual(index_package(package())[2][0]['name'], 'a.car')

    def test_empty_slot(self):
        data = struct.pack('>8s4I', b'R3Dl1n3\0', 1, 0, 0, 0) + bytes(268)
        self.assertEqual(index_package(data)[2], [])

    def test_rejects_bad_inputs(self):
        for data in [b'', package()[:100], package(offset=0), package(packed=100),
                     package(name=b'../a'), package(name=b'x'*256), package(name=b'')]:
            with self.subTest(data=data[:30]):
                with self.assertRaises(ValueError):
                    index_package(data)


if __name__ == '__main__':
    unittest.main()
