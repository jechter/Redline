import sys,struct,io,wave,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools/asset'))
from audio import decode,ima_pcm,wav

def asnd(payload,frames=None,rate=44100):
    return b'asnd'+struct.pack('>II4s',len(payload)*2 if frames is None else frames,rate*65536,b'mIMA')+payload

def aiff(pcm=b'\x12\x34\xff\xfe',offset=0):
    comm=struct.pack('>hIhHQ',1,len(pcm)//2,16,16398,44100<<48)
    sound=struct.pack('>II',offset,0)+b'\0'*offset+pcm
    chunks=b'COMM'+struct.pack('>I',len(comm))+comm+b'SSND'+struct.pack('>I',len(sound))+sound
    return b'FORM'+struct.pack('>I',len(chunks)+4)+b'AIFF'+chunks
class Audio(unittest.TestCase):
    def test_known_nibbles(self):
        self.assertEqual(struct.unpack('<5h',ima_pcm(bytes([0x17,0x8f,0]),5)),(1,12,10,-15,-12))
        for byte in (0x77,0xff):
            values=struct.unpack('<200h',ima_pcm(bytes([byte])*100,200))
            self.assertTrue(all(-32768<=x<=32767 for x in values))
            self.assertEqual(values[-1],32767 if byte==0x77 else -32768)
    def test_wav(self):
        encoded,meta=wav(asnd(b'\x17\x8f'));self.assertEqual(meta,dict(rate=44100,channels=1,frames=4))
        with wave.open(io.BytesIO(encoded)) as f:
            self.assertEqual((f.getnchannels(),f.getsampwidth(),f.getframerate(),f.getnframes()),(1,2,44100,4))
            self.assertEqual(f.readframes(4),ima_pcm(b'\x17\x8f',4))
    def test_aiff(self):
        for offset in (0,2):self.assertEqual(decode(aiff(offset=offset)),(b'\x34\x12\xfe\xff',44100,1))
    def test_reject(self):
        fixtures=[b'',b'asnd',asnd(b'\0',0),asnd(b'\0',100),asnd(b'\0',10_000_001),asnd(b'\0',2,100),asnd(b'\0')[:-1],asnd(b'\0')+b'\0',asnd(b'\0').replace(b'mIMA',b'nope'),aiff()[:-1]]
        bad=bytearray(aiff());bad[28:30]=b'\x7f\xfe';fixtures.append(bad)
        for data in fixtures:
            with self.subTest(data=data[:16]):
                with self.assertRaises(ValueError):decode(data)
if __name__=='__main__':unittest.main()
