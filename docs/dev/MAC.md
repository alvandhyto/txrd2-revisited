# The Mac app

`txrd2r_app` is the same game as `txrd2r`, in an app that is started like any other: from the Applications folder, Spotlight or the Dock.

```bash
tools/make_mac_app.sh                 # builds "TXR Drift 2.app" in build-mac/ and puts it into /Applications
TXRD2R_APPS=~/Applications tools/make_mac_app.sh build-mac -DTXRD2R_MAC_ICON=/path/to/icon.png
```

- `-DTXRD2R_MAC_ICON`: a square PNG, 1024x1024; `tools/make_mac_icon.swift` gives it macOS' corners and margin. Without it the app has the
  project's own icon. Pictures of the original game don't belong in the repository.
- `-DTXRD2R_MAC_SIGN`: who signs it, as `codesign --sign` takes it. The default `-` is nobody (ad hoc): fine on the Mac that built it, but
  macOS may ask again for the Downloads folder after each new build. With an "Apple Development" certificate it should ask once.
- It is built for the Mac it is built on, not notarized: another Mac would refuse it at first.

## Started without a disc image
Any build started without one behaves as the app does (`src/app/player_disc.*`):
- The first time it asks for the player's .iso with the system's file dialog and remembers where it is. It asks again when the file is gone or can't be played.
- `disc.txt` (that path), `extras.txt` and `keyboard.txt` lie in the app's own folder, `~/Library/Application Support/txrd2r/`. A start
  with a disc image on the command line keeps using the two files in the current folder.
- Saves are the same as with the command line: `memcards` beside the disc image. If that folder can't be made, `memcards` in the app's own folder.
- Options still work: `open -a "TXR Drift 2" --args --timing`.

If macOS was told not to let the app into the folder with the disc image: System Settings, Privacy & Security, Files and Folders.
