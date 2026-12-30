# The iPhone app

Not run on a phone yet. SDL_GPU doesn't support the iOS Simulator, so it needs a real iPhone (A9 or newer, iOS 16).

## Building
On a Mac with Xcode (from the App Store) and CMake:

```bash
tools/make_ios_project.sh      # makes build-ios/txrd2r.xcodeproj and opens it
```

In Xcode: the scheme `txrd2r` and the iPhone at the top; target `txrd2r`, Signing & Capabilities, choose your team (a free Apple ID
will do; the app then has to be installed again every 7 days). If the identifier is taken, make the project with another:
`tools/make_ios_project.sh build-ios -DTXRD2R_IOS_BUNDLE_ID=com.example.txrd2r`. For full speed set the scheme's build configuration
to Release (Edit Scheme, Run). Then Run. The phone needs Developer Mode (Settings, Privacy & Security), and with a free Apple ID the
developer has to be trusted once (Settings, General, VPN & Device Management).

Another icon: `-DTXRD2R_IOS_ICON=/path/to/icon.png` (1024x1024, no transparency). It is only copied into the build folder; pictures
of the original game don't belong in the repository.

## The disc image
The app has none of the game in it. At the first start it asks for the player's own .iso with the system's file picker, reads it
where it lies and remembers it by a bookmark. An .iso in the app's own folder (Files, On My iPhone, TXR Drift 2; or the Finder's Files
tab with the phone connected) is found without asking. When it is gone or isn't a supported disc, the app asks again.

## What differs from the other systems
`src/platform/phone.hpp` (`kPhone`), `src/platform/ios/`:
- The window comes before the disc, as the picker needs it.
- Saves (`memcards/`), `extras.txt` and `keyboard.txt` lie in the app's own folder, visible in Files.
- First start: WIDE, and 75 % resolution. GRAPHICS' SCREEN row has only FULL.
- FRAME RATE at 120 needs a phone with a 120 Hz screen (APP.md "More pictures than ticks").
- Photos (PHOTO.md) go to the system's Photos, with permission only to add them.
- The touch controls are on (TOUCH.md). Landscape only; leaving at the bottom edge takes two swipes.
- When the app goes out of sight nothing is ticked, drawn or heard; when it comes back a race is paused
  (`watch_app` in `main.cpp`, `TouchControls::pause`).
- Only the app is built, not the tests or the tool, and SDL is always fetched.

## Open
Speed, memory and heat; the cutout and rounded corners against the controls; the silent switch mutes the game (SDL's default).
