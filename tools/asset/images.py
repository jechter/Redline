"""Bounded offline PICT decoding via ImageMagick, never a proprietary Mac SDK."""
import io
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path
from PIL import Image

def pict_image(data):
    if len(data)<526 or len(data)>32*1024*1024:
        raise ValueError('Invalid PICT size')
    top,left,bottom,right=struct.unpack_from('>4h',data,514)
    width,height=right-left,bottom-top
    if not (0<width<=4096 and 0<height<=4096):
        raise ValueError('Unsupported PICT bounds')
    direct=pict_rgba_direct(data,width,height)
    if direct is not None:return direct
    command=shutil.which('magick') or shutil.which('convert')
    if not command:
        raise ValueError('ImageMagick is required to decode original PICT UI images')
    # The PICT reader requires a seekable input, not a stdin pipe.
    with tempfile.TemporaryDirectory(prefix='redline-pict-') as tmp:
        path=Path(tmp)/'image.pct';path.write_bytes(data)
        result=subprocess.run([command,'-limit','memory','64MiB','-limit','map','64MiB',
            '-limit','disk','0','-limit','width','4096','-limit','height','4096',
            str(path),'-depth','8','png:-'],capture_output=True,timeout=15,check=True)
    image=Image.open(io.BytesIO(result.stdout))
    if image.size!=(width,height):raise ValueError('PICT decoded dimensions disagree')
    # Preserve decoded channels. Do not invent a color key or substitute artwork.
    return image.convert('RGBA')

def pict_rgba_direct(data, width, height):
    """Preserve the authored alpha in a single 32-bit, four-plane DirectBitsRect.

    ImageMagick discards this QuickDraw alpha (stock snow becomes white squares).
    This restricted path accepts only an unscaled full-image copy, not general
    PICT compositing. All other PICT records remain on the existing importer.
    """
    matches=[]
    for pos in range(512,len(data)-70,2):
        if data[pos:pos+2]!=b'\x00\x9a':continue
        base,row,top,left,bottom,right,version,pack,packed,hres,vres,kind,bits,components,component_bits,plane,table,reserved=struct.unpack_from('>IH4hHHIIIHHHHIII',data,pos+2)
        rect=struct.pack('>4h',top,left,bottom,right)
        if (row&0x8000 and (row&0x7fff)==width*4 and (top,left,bottom,right)==(0,0,height,width)
            and version==0 and pack==4 and kind==16 and bits==32 and components==4 and component_bits==8
            and data[pos+52:pos+68]==rect+rect and struct.unpack_from('>H',data,pos+68)[0] in (0,64)):
            matches.append(pos)
    if len(matches)!=1:return None
    offset=matches[0]+70;out=bytearray()
    for y in range(height):
        count_size=2 if width*4>250 else 1
        if offset+count_size>len(data):raise ValueError('Truncated PICT row size')
        count=int.from_bytes(data[offset:offset+count_size],'big');offset+=count_size
        end=offset+count
        if end>len(data):raise ValueError('Truncated PICT row')
        row=bytearray()
        while offset<end:
            control=data[offset];offset+=1
            if control<=127:
                n=control+1
                if offset+n>end:raise ValueError('Truncated PICT literal')
                row.extend(data[offset:offset+n]);offset+=n
            elif control!=128:
                if offset>=end:raise ValueError('Truncated PICT repeat')
                row.extend(bytes([data[offset]])*(257-control));offset+=1
            if len(row)>width*4:raise ValueError('Oversized PICT row')
        if len(row)!=width*4:raise ValueError('Incorrect PICT planar row size')
        for x in range(width):out.extend((row[width+x],row[2*width+x],row[3*width+x],row[x]))
    # No later pixel operation may be silently ignored.
    if data[offset:].strip(b'\x00')!=b'\xff':return None
    return Image.frombytes('RGBA',(width,height),bytes(out))
