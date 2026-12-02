"""Checked readers for the original big-endian disk formats (no host structs)."""
import math
import struct


def require(condition, message):
    if not condition:
        raise ValueError(message)


def model(data):
    require(len(data) >= 28, 'truncated model header')
    nv, nn, nt, nf, nm, flags, radius = struct.unpack_from('>6If', data)
    face_size = 64 if flags & 2 else 52
    end = 28 + nv*12 + nn*12 + nt*8 + nf*face_size + nm*80
    require(end <= len(data), 'truncated model arrays')
    require(math.isfinite(radius) and radius >= 0, 'invalid model radius')
    p = 28
    def vectors(count, width):
        nonlocal p
        values = list(struct.iter_unpack('>' + 'f'*width, data[p:p+count*width*4]))
        p += count*width*4
        require(all(math.isfinite(x) for v in values for x in v), 'nonfinite model vector')
        return values
    vertices, normals, texels = vectors(nv, 3), vectors(nn, 3), vectors(nt, 2)
    faces = []
    for i in range(nf):
        record = struct.unpack_from('>'+'i'*(face_size//4), data, p+i*face_size)
        mat = record[0] & 0x7fffffff
        require(record[0] == -1 or mat <= (nm//2 if flags&2 else nm), 'invalid material index')
        corners = []
        stride = 5 if flags & 2 else 4
        for j in range(3):
            c = record[1+j*stride:1+(j+1)*stride]
            vi, ni, ti = c[:3]
            require(1 <= vi <= nv, 'invalid vertex index')
            require(ni == -1 or 1 <= ni <= nn, 'invalid normal index')
            require(ti == -1 or 1 <= ti <= nt, 'invalid texture index')
            t2 = c[3] if flags&2 else -1
            require(t2 == -1 or 1 <= t2 <= nt, 'invalid second texture index')
            corners.append((vi, ni, ti, t2))
        faces.append((0 if record[0] == -1 else mat, corners, bool(record[0] & 0x80000000)))
    p += nf*face_size
    materials = []
    for i in range(nm):
        raw = data[p+i*80:p+i*80+32]
        require(b'\0' in raw, 'unterminated material texture name')
        name = raw.split(b'\0',1)[0].decode('mac_roman')
        _, mf, shine, *colors = struct.unpack_from('>IIf9f', data, p+i*80+32)
        require(all(math.isfinite(x) for x in [shine]+colors), 'nonfinite material')
        materials.append(dict(texture=name, flags=mf))
    # Historical assets can contain trailing bytes; don't interpret them as structs.
    return dict(vertices=vertices, normals=normals, texels=texels, faces=faces,
                materials=materials, multitexture=bool(flags&2), trailing=len(data)-end)


def road(data):
    require(len(data) >= 4, 'truncated road')
    count, = struct.unpack_from('>I', data)
    require(count >= 2 and 4+44*count <= len(data), 'invalid road size')
    rows = [struct.unpack_from('>6fIfI2f', data, 4+i*44) for i in range(count)]
    # +infinity is the original 'interpolate racing line' sentinel (track > 1).
    require(all(math.isfinite(x) for row in rows for i, x in enumerate(row) if i != 9), 'nonfinite road value')
    require(all(not math.isnan(row[9]) and row[9] != -math.inf for row in rows), 'invalid racing line')
    return rows


def texture_levels(data):
    require(len(data) >= 4, 'truncated texture header')
    count, = struct.unpack_from('>I', data)
    require(0 < count <= 32 and 4+4*count <= len(data), 'invalid texture level count')
    result = []
    for i in range(count):
        offset, = struct.unpack_from('>I', data, 4+4*i)
        require(4+4*count <= offset <= len(data)-36, 'invalid texture offset')
        packed, target, level, internal, w, h, border, fmt, typ = struct.unpack_from('>9I', data, offset)
        require(target == 0x0de1 and 0 < w <= 16384 and 0 < h <= 16384 and border == 0, 'unsupported texture dimensions/target')
        if packed:
            require(internal in (0x83f0,0x83f1,0x83f2,0x83f3), 'unsupported DXT format')
            size = ((w+3)//4)*((h+3)//4)*(8 if internal in (0x83f0,0x83f1) else 16)
            require(packed == size, 'invalid compressed texture length')
        else:
            require(fmt in (0x1907,0x1908,0x1909) and typ == 0x1401, 'unsupported raw texture format')
            size = w*h*{0x1907:3,0x1908:4,0x1909:1}[fmt]
        require(offset+36+size <= len(data), 'truncated texture pixels')
        result.append(dict(width=w,height=h,level=level,internal=internal,format=fmt,
                           packed=bool(packed),pixels=data[offset+36:offset+36+size]))
    return result
