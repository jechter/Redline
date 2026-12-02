# Original Redline packer sources

Imported unchanged from the author's supplied `packer.zip`.

- `main.c`: original Mac packer application.
- `compress.h`, `LZRW.H`, `LZRW3-A.C`, `port.h`: compression interface, implementation and portability definitions.

`LZRW3-A.C` credits Ross Williams and explicitly declares the implementation public domain. Its original notices are retained. The Redline author confirmed that the other packer code was written by them and authorized its inclusion in this repository. This records provenance and import permission; it does not assign a new license to the author's code.

Finder metadata, CodeWarrior project files and the old resource file are not included in this source import. The complete reference archive remains outside Git in this workspace.

These are historical sources, not yet a portable build. `main.c` depends on the game's Mac-specific file layer, and `port.h` assumes legacy integer widths. The original Xcode project references a sibling `../packer/` directory; this repository instead stores the sources here at `packer/`. Future portable build configuration must use this location explicitly.
