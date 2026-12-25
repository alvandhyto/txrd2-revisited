# Disc access: how ours works

Code: `src/disc/`, `src/formats/ucl.cpp`, `src/vfs/`.

## Flow

1. `IsoImage::open` reads the primary volume descriptor at sector 16. Lookups go through directories one
   component at a time, ignore case, and drop `;1`.
2. `identify_disc` reads `SYSTEM.CNF`, finds the BOOT2 executable and hashes it with SHA-1. Only a hit in
   `known_releases()` counts as a supported release.
3. `BuildArchive::open` loads the whole TOC (318 KB) into memory and checks every internal entry against the size
   of BUILD.DAT. External entries are matched to movie files by reading the `\MOV\...PSS;1` paths from the
   player's executable and checking every file size. If the whole list doesn't line up, nothing is matched.
4. `BuildArchive::read` returns an entry's real contents: decompressed, or read from the matched `.PSS`.
5. `Vfs::load` is the only call game code should use. It checks mod override directories first
   (`<dir>/NNNNN.bin`, decompressed contents), then the disc.

## Deliberate choices

- We decode what the disc contains, not what its UCL headers claim (ucl_nrv2b.md §1).
- `File` reads go through one mutex per file. That's simple and fast enough: unpacking all of BUILD.DAT takes
  about 1 s on 4 cores in the dev VM.
- Movies are exposed as raw `.PSS` bytes. Demuxing belongs to the movie format work in M2.

## Known gaps

- Only 2048-byte-sector `.iso` images. No CHD and no 2352-byte `.bin` yet.
- Only one known release (NTSC-U). PAL and NTSC-J need their hashes, read from real discs.
- Only the g++ build has been run so far (the dev VM has no CMake). CMake, Clang/macOS and MSVC are untested.
