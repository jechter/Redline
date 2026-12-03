import math
from pathlib import Path
import struct
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools/asset'))
from formats import model,road,texture_levels
from build_preview import definition
from images import pict_image


class FormatTests(unittest.TestCase):
    def test_minimal_model(self):
        data=struct.pack('>6If',0,0,0,0,0,0,0)
        self.assertEqual(model(data)['vertices'],[])
        self.assertEqual(model(data+b'legacy')['trailing'],6)
        with self.assertRaises(ValueError):model(data[:27])
        with self.assertRaises(ValueError):model(struct.pack('>6If',0xffffffff,0,0,0,0,0,0))

    def test_force_opaque_face_flag(self):
        data=struct.pack('>6If',1,0,0,1,1,0,1)+struct.pack('>3f',0,0,0)
        data+=struct.pack('>I',0x80000001)+struct.pack('>4i',1,-1,-1,-1)*3
        data+=b'null.raw'+bytes(24)+struct.pack('>IIf9f',0,2,0,*([0]*9))
        face=model(data)['faces'][0]
        self.assertEqual(face[0],1)
        self.assertTrue(face[2])

    def test_road_sentinel(self):
        row=struct.pack('>6fIfI2f',0,0,0,0,1,0,0,0,0,math.inf,1)
        self.assertEqual(road(struct.pack('>I',2)+row*2)[0][9],math.inf)
        broken=bytearray(struct.pack('>I',2)+row*2)
        struct.pack_into('>f',broken,4,math.nan)
        with self.assertRaises(ValueError):road(broken)
        with self.assertRaises(ValueError):road(b'\0\0\0\2')

    def test_pict_bounds_reject_before_external_decoder(self):
        for data in [b"",bytes(526),bytes(514)+struct.pack(">4h",0,0,5000,5000)+bytes(4)]:
            with self.assertRaises(ValueError):pict_image(data)

    def test_texture_bounds(self):
        data=struct.pack('>2I9I',1,8,0,0xde1,0,0x1908,1,1,0,0x1908,0x1401)+bytes([1,2,3,4])
        self.assertEqual(texture_levels(data)[0]['pixels'],bytes([1,2,3,4]))
        with self.assertRaises(ValueError):texture_levels(data[:-1])
        with self.assertRaises(ValueError):texture_levels(struct.pack('>I',0xffffffff))

    def test_definition_indexed_arrays_and_cr(self):
        fields,records=definition(b'; comment\rcarName "Mustang"\r# 0\rwheels.pos {1,2,3}\r# 1\rwheels.pos {4,5,6}\r# 0\rlights.pos {0,0,0}\r')
        self.assertEqual(fields['carName'],'"Mustang"')
        self.assertEqual(records[0]['wheels.pos'],'{1,2,3}')
        self.assertEqual(records[1]['wheels.pos'],'{4,5,6}')


if __name__=='__main__':unittest.main()
