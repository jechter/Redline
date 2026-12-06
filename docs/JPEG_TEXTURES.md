# Plug-in JPEG textures (milestone 30)

The supplied Audi R8 package references JPEG material images, including
`r8prod_badging.jpg`. These were previously rejected as unsupported. The runtime
now accepts `.jpg` / `.jpeg` textures directly from local plug-in bytes; no
conversion service, server upload or substituted stock art is involved.

## Decoder and bounds

`browser/jpeg.js` checks the JPEG marker/segment/scan structure and dimensions
before invoking the browser's image decoder. Supported formats are Huffman-coded
8-bit sequential/baseline or progressive JPEG, with one grayscale or three
RGB/YCbCr components. Bounds: 128 MiB encoded, 4096×4096 pixels, 65,536 markers,
1,024 scans. CMYK, high-bit-depth, lossless/arithmetic coding, truncated marker
structure and trailing data are explicitly rejected. Entropy decoding is delegated
to the platform decoder; this is not an exhaustive JPEG validator/fuzzer guarantee.

Textures use unrotated, unmanaged image samples, consistent with the raw PNG
texture path: EXIF/ICC application segments are removed, and bitmap decoding
requests no color-space conversion, premultiplication or orientation. JFIF and
Adobe APP14 markers remain because they can specify RGB/YCbCr interpretation.
JPEG has no alpha, so Canvas readback cannot erase hidden RGB through alpha
premultiplication. Every output alpha byte is opaque. PNG remains on its separate
exact-byte decoder, with transparency/hidden RGB preserved.

Browser JPEG decoders may differ slightly in IDCT/chroma rounding. No exact
Mac QuickTime JPEG-decoder or color-management parity is claimed. OffscreenCanvas
is used when available; ordinary Canvas is the readback fallback. A current
browser with `createImageBitmap` support is required.

Decoding is serial and demand-loaded. Original dimensions are retained, RGBA is
uploaded through the existing texture path, and encoded staging is released after
successful upload. Decoded bitmaps and Canvas backing stores are released on
success or failure. A present corrupt/unsupported JPEG errors with its filename;
only genuinely missing material images follow the existing original `null.raw`
fallback. Unreferenced package files are not eagerly decoded.

## Verification

- `node tests/jpeg_test.cjs`: bounded headers/segments/scans, supported formats,
  rejected malformed/unsupported formats, metadata policy, cleanup, dimension
  mismatch and original package-name lookup.
- `NODE_PATH=/usr/local/lib/node_modules node tests/browser_jpeg.cjs`: independently
  generated baseline/progressive/grayscale samples compared with Pillow RGBA
  (at most ±2 RGB rounding units), opaque alpha, EXIF/ICC policy and both Canvas
  paths. These fixtures contain no third-party content.
- `NODE_PATH=/usr/local/lib/node_modules node tests/browser_jpeg_plugin.cjs '<Audi R8.redplug path>'`:
  actual supplied package imported without page navigation or Wasm replacement,
  original material JPEGs, all five authored paints, 1151×1096 PNG wheels, released
  staging, original-menu human driving, original stencil shadows and no GL errors.

The supplied archive/images are local test inputs only; they are not committed
or redistributed. Its unused `white.gif` is not a claim of GIF texture support.
