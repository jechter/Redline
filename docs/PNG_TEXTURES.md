# Plug-in PNG textures (milestone 27)

Uncached PNG textures in `.redplug` files are now decoded locally instead of rejected. The supplied **Peugeot_206_wrc.redplug** was used to verify both its tarmac/dirt car definitions, body liveries/alternate paint, glass, wheel/brake, steering-wheel and clip textures, and actual human Simulation driving.

## Decoder and rendering

- Static, non-interlaced **8-bit RGB, RGBA, grayscale, grayscale+alpha and indexed** PNGs; indexed/grayscale/RGB `tRNS` transparency.
- All five PNG row filters, chunk CRCs, ordering, palette bounds, dimensions and exact inflated-byte-count validation.
- At most 4096×4096 pixels and 128 MiB encoded data per image, with bounded decompression and declared output length. Requires a modern browser with `DecompressionStream('deflate')`.
- Preserves straight/unassociated RGBA bytes, including RGB under zero alpha. No Canvas round-trip, premultiplication or automatic ICC conversion is used. Embedded color-profile metadata is not applied; original-Mac color-management parity remains a separate renderer limitation.
- Original dimensions—including the Peugeot's 600×600 wheel and 360×360 steering texture—reach WebGL 2. PNGs have no stored mip chain; the existing RGBA upload generates mipmaps. Original `.txr` mip behavior is unchanged.
- PNGs are demand-loaded with the car/paint. Each image is decoded/uploaded in turn rather than retaining a whole batch of expanded RGBA images; encoded staging buffers are released after upload. Loading reports include PNG decode time.

16-bit, sub-8-bit and Adam7/interlaced PNGs remain unsupported and fail explicitly. This does not add TIFF/PICT codecs or claim universal plug-in compatibility. A present but malformed/unsupported image never silently falls back to stock art.

## Peugeot package caveat

All **eight supplied PNGs** matched Pillow's independently decoded RGBA output byte-for-byte. The tarmac model has its required textures.

The dirt-wheel model additionally references **`wrc_tread.png` and `wrc_wheel.png`**, neither of which is in the supplied archive or base package. The original `TexturesSelectTex(kFileErr)` uses `null.raw`; the browser now follows that missing-reference behavior with an explicit warning. Dirt wheels therefore lack their authored tread/rim artwork until a companion package supplies those files. These are genuinely missing files, not PNG decode failures. Corrupt *present* textures still produce errors.

## Verification

- `node tests/png_test.cjs`: exact filter/color/transparency pixels, hidden RGB, malformed chunks/CRC, unsupported formats/dimensions, inflation bounds and missing-reference versus malformed-image behavior.
- `NODE_PATH=/usr/local/lib/node_modules node tests/browser_png_plugin.cjs /path/to/Peugeot_206_wrc.redplug`: actual imported package, both cars, alternate paint, non-power-of-two textures, released staging buffers, original-menu human driving and GL. The user-supplied package/images are not redistributed in Git.
- Independent comparison of all supplied image pixels against Pillow; existing full package/file-picker/cached-texture/protected-definition regressions pass. Native CTest is 33/33. No physics equations or 75 Hz timing changed.
