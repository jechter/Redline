import struct,sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools/asset'))
from images import pict_image
class PictAlpha(unittest.TestCase):
 def fixture(self):
  rect=struct.pack('>4h',0,0,1,2)
  header=bytes(512)+b'\0\0'+rect+b'\0\x11\x02\xff'
  pixmap=struct.pack('>IH4hHHIIIHHHHIII',255,0x8008,0,0,1,2,0,4,0,72<<16,72<<16,16,32,4,8,0,0,0)
  # Planar alpha, red, green, blue; one transparent white and one opaque white.
  pixels=bytes([0,255,255,255,255,255,255,255])
  return header+b'\0\x9a'+pixmap+rect+rect+b'\0\x40'+bytes([9,7])+pixels+b'\0\xff'
 def test_authored_alpha(self):
  image=pict_image(self.fixture());self.assertEqual(image.size,(2,1));self.assertEqual([image.getpixel((x,0)) for x in range(2)],[(255,255,255,0),(255,255,255,255)])
 def test_truncated_row(self):
  with self.assertRaises(ValueError):pict_image(self.fixture()[:-6])
if __name__=='__main__':unittest.main()
