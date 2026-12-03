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
