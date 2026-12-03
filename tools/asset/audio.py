"""Independent checked asnd/mIMA and PCM AIFF conversion to standard PCM WAV.

mIMA is mono continuous IMA ADPCM, high nibble first, zero initial state.
The 16-byte asnd header stores frame count, 16.16 rate and codec in big endian.
No SDK implementation or headers are used.
"""
import io
import math
import struct
import wave
STEP=[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
INDEX=[-1,-1,-1,-1,2,4,6,8]*2

def require(value,message):
    if not value:raise ValueError(message)

def ima_pcm(payload,frames):
    require(0<frames<=10_000_000 and len(payload)==(frames+1)//2,'Invalid IMA sample count')
    out=bytearray();prediction=index=0
    for i in range(frames):
        byte=payload[i//2];n=(byte>>4) if not i%2 else byte&15;s=STEP[index]
        delta=(s>>3)+(s if n&4 else 0)+(s>>1 if n&2 else 0)+(s>>2 if n&1 else 0)
        prediction=max(-32768,min(32767,prediction+(-delta if n&8 else delta)))
        index=max(0,min(88,index+INDEX[n]));out+=struct.pack('<h',prediction)
    return bytes(out)

def decode(data):
    require(len(data)>=16,'Truncated sound')
    if data[:4]==b'asnd':
        frames,rate,codec=struct.unpack_from('>II4s',data,4);rate=rate/65536
        require(codec==b'mIMA','Unsupported asnd codec')
        require(rate.is_integer() and 8000<=rate<=96000,'Invalid sound sample rate')
        return ima_pcm(data[16:],frames),int(rate),1
    require(data[:4]==b'FORM' and data[8:12]==b'AIFF','Unsupported sound container')
    end=8+struct.unpack_from('>I',data,4)[0];require(end<=len(data),'Truncated AIFF')
    chunks={};p=12
    while p+8<=end:
        tag,size=struct.unpack_from('>4sI',data,p);p+=8;require(p+size<=end,'Truncated AIFF chunk');chunks[tag]=data[p:p+size];p+=size+(size&1)
    require(len(chunks.get(b'COMM',b''))>=18 and len(chunks.get(b'SSND',b''))>=8,'Missing AIFF chunks')
    c=chunks[b'COMM'];channels,frames,bits=struct.unpack_from('>hIh',c);exponent,mantissa=struct.unpack_from('>HQ',c,8)
    require(16395<=exponent<=16399 and mantissa>=2**63,'Invalid AIFF rate')
    rate=math.ldexp(mantissa/2**63,exponent-16383)
    require(channels in (1,2) and bits==16 and 0<frames<=10_000_000 and rate.is_integer() and 8000<=rate<=96000,'Unsupported AIFF PCM')
    sound=chunks[b'SSND'];offset=struct.unpack_from('>I',sound)[0];start=8+offset;size=frames*channels*2
    require(start+size<=len(sound),'Truncated AIFF samples');raw=sound[start:start+size]
    pcm=bytearray(size);pcm[0::2]=raw[1::2];pcm[1::2]=raw[0::2]
    return bytes(pcm),int(rate),channels

def wav(data):
    pcm,rate,channels=decode(data);out=io.BytesIO()
    with wave.open(out,'wb') as stream:
        stream.setnchannels(channels);stream.setsampwidth(2);stream.setframerate(rate);stream.writeframes(pcm)
    return out.getvalue(),dict(rate=rate,channels=channels,frames=len(pcm)//(2*channels))
