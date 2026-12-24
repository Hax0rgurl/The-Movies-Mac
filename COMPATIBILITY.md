# Compatibility notes and test results

Changes to mac32 for the Mac port of The Movies, December 23, 2026. We started from [dcfed5b](https://github.com/Shagulka/mac32/tree/dcfed5b9ad1ca1356bddd39ac6a26e564d536c28). Changes include the Makefile, host modules and additional .inc files in [mac32/src](mac32/src), the launcher and the tests. This source snapshot omits unrelated upstream application patches. The patch entry point is empty. No guest binaries are distributed.

## What was actually tested

| Test | Evidence | Limit |
| --- | --- | --- |
| Direct launch on Apple Silicon | The installed Mac 1.0 Mach-O has i386 and ppc_7400 slices. Direct execution failed with a CPU type error. | No arm64 or x86_64 slice. |
| Stock Mac game with the translator | Feral settings opened. The restart loop was resolved. Original disc prompt remained with a mounted image. | Physical media untested. There is no verified stock path beyond that prompt here. |
| Local 1.5 integration on M4 Pro, macOS 27.3.1 | Play, original menu, live 3D studio and time progression. Observed camera movement, people, faces, sound and controls. | Isolated test copy differed in the main executable and ZonicLib. Neither file is included. |
| Community source | Compiled in a separate directory. Both signatures, translator self-test, component tests against the local isolated copy and launcher check passed. | A separate full playthrough of this build has not been performed. |

The launcher is a separate program. The local launcher carried version 1.4 when testing the 1.5 host. The community launcher uses paths relative to its own folder, narrows the child environment and keeps the game and profile out of Git. Keep the checkout together.

## How the runtime got to the studio

### Loading and inventory

The Windows port’s large-address flag does not apply to the Mac executable. The Intel host uses 4 KiB pages on the test machine. Its image lives above the guest’s low 4 GiB. Guest pointers are still 32 bits. mac32 loads the i386 slice and its frameworks, maps symbols and adapts guest calls to the 64-bit host. Rosetta handles the Intel host on Apple Silicon.

The initial import list was too broad to tell us what broke first. We grouped missing symbols by subsystem, then followed direct calls from startup, movie, input, audio and studio routines. An early scan covered 17 images and 56,934 labels. That approach let us test groups before starting the game. It misses indirect calls, and it can include branches that never execute.

### Launcher and settings

- Implemented the startup QuickTime calls beginning with `EnterMovies`, version reporting and alert handling. Added support for legacy menus and resources, Carbon windows, controls, dialogs, layout, icons, guest-sized buffers and event dispatch.
- Separated the Carbon view hierarchy from AppKit’s internal views. This made parent lookups and reparenting work.
- The language menu rejected the old insert-at-end value 32767. Comparing the original and current selection then looked like a language change on every Play. Normalizing that value to the menu length fixed the restart request. Tested one-based selections 2 and 1.
- Mapped `PBHGetVolParmsSync` to native volume information with the guest field layout. Short and full buffer tests passed. The original disc prompt persisted. Stop at a repeated prompt and record the exact stage. Do not change authentication or substitute media.

### Windows, files and threads

The engine creates a class 13 custom window at zero initial size. The window bridge now accepts it. Read-only path mapping and directory enumeration let the engine open all three EN-UK text databases on the mounted data volume. Added thread handle translation, guest stacks for callbacks, memory handles, file position, dates, list operations, keyboard and user-name calls. The thread fixture originally returned -618 and later returned the expected 6.

### Video and the crash after the logos

All 18 missing imports found by the direct video scan were handled as one batch. AVAssetReader supplies BGRA frames and original timing. The bridge handles track metadata, flags, seek, end, loop, QuickDraw buffers, bounds, locking, stride and 16/32-bit copies. The game’s own Macdoze callback receives the frames.

| Local clip | Frames through the callback |
| --- | ---: |
| Robosoft | 132 |
| Feral | 57 |
| frontend_intro | 328 |
| frontend_loop | 1,710 |

All 2,227 timed frame deliveries passed. This measures callback delivery and sampled pixel changes. Lip sync, export and general QuickTime support remain unverified.

After the logos, `objc_release + 34` was traced to the second cursor replacement in BigCursor. Direct destruction of an NSCursor conflicted with an AppKit reference. The bridge releases the caller’s reference for that legacy operation. A regression test exercised 32 replacements and hotspots. The main menu then opened.

### Clicks, dragging and a freeze

The device queue received press and release at (37,249), but the game recorded (644,784). A later global mouse query sampled an unrelated desktop location. The event bridge retains the event point for up to 250 ms and sends movement before a button at a new location. A centered window also left stale screen bounds. Use the same logical origin for the 800 × 600 drawable, Carbon locations and global mouse. A bounds notification experiment regressed the menu and was removed.

The original input methods now agree on both coordinates. Tests cover device state, separate and same-frame clicks, negative controls, movement, drag and release, and five positions before and after centering. The original menu accepted clicks on both sides.

The freeze had a second cause. A key-manager call for key 14 returned the pointer in place of a status code. The guest skipped its unlock. Returning success and writing the pointer through the output argument restored the unlock path. The regression checks pointer identity and a second thread’s nonblocking lock attempt.

**Still intermittent** A candidate drag panned the camera and a later attempt did not hire the candidate. A player reported a script reaching the room and snapping back, then working again in the same unchanged session. The issue recurred. The next observed pickup produced a star trail and a moving script, but the icon had also changed to a writing indicator. The actual release was not captured. No sale or cast change was independently confirmed. See the [trackpad test](CONTRIBUTING.md#trackpad-test). A passing event-order test alone does not prove a drop was accepted.

### Why a project can snap back

A star trail and a blue floor plan indicate pickup and hover. The room still checks the project. In the observed rejected sale, the on-screen project was in **Scriptwriting**. The Mac game’s selling room rejects that phase. Begin Casting also tests readiness during writing and design and checks for an existing assignment. These checks explain a legitimate rejection even when the cursor works.

Check the right-hand project information. Wait for **Script Complete**. For a new movie, open an empty Casting Office and use **Begin Casting**. For a sale, look for a price over the Star & Script Selling Facility before releasing. A drop that still fails with a finished script, correct room and active action label deserves a separate input report. No room rules were changed.

### Advanced Movie Maker timing in 1.5.1

The earlier 1.5 session ended on a shot-set selection in Advanced Movie Maker. The fatal call chain was `ShotSetSelected` → `WasDoubleClicked` → Macdoze `GetDoubleClickTime` → missing `GetDblTime`. This stop was separate from the script in progress.

The expanded preflight detected both missing timing calls on the old build and blocked integration. The new bridge converts AppKit’s double-click interval to Carbon ticks. Macdoze forwards the value to the game, which does its own conversion. The caret bridge uses the exported legacy system function on the UI thread when available, with a half-second fallback. No system settings change.

On the test machine the original guest wrappers saw 30 ticks for double-click and 34 for caret, with a 566 ms blink result. The game’s own double-click function on an isolated window fixture accepted an immediate click and rejected an expired one. Both tests are part of `bash build.sh --check`. The full offline batch passed. These tests exercise the timing decision independently of the editor UI.

The direct selection scan still reaches a potential `NewWindow` call through an image dump path. This branch has not been observed failing live. Report the actual call and triggering action if it is reached. Do not treat every possible branch as a startup failure.

### Black faces

AGL requests for individual red, green and blue sizes (8, 9, 10) produced error 10000. Translate them to the CGL aggregate color size. Back auxiliary class 6 windows with framebuffer attachments and support both front buffer copies and surface textures. Both paths returned the expected RGBA (191,128,64,255). In the live studio, five Stage School candidates had visible features and animated expressions. Extreme camera proximity could still clip the model.

### Sound

The device opened while the mixer remained silent. `AudioConverterFillComplexBuffer` needed bidirectional buffer-list conversion and a callback per bus. Before the fix, 74 converter requests produced no nonzero callbacks. Afterward, 14 of 14 rendered audio from two sources, with seven nonzero mixed blocks. The test uses a local sound from the installed game.

Macdoze also needed an HFS path for existing mounted audio banks. The original reader passed a header check and a byte comparison at the first RIFF chunk. In the live studio, music, a button effect and birds were audible. Two short samples were silent before sound returned. Continuous audio, dialogue, radio and movie editing remain open.

## Reproduce without a launch

Follow the [build and local setup](README.md#build-the-runtime) first. From the checkout run

```sh
python3 -B inventory.py --clone
python3 -B startup.py --paths
python3 -B startup.py --video
bash build.sh --check
```

The reference inventory fell from 866 to 610 in 1.5 and 608 in 1.5.1, counting distinct unresolved names across the host and game. The stage scan reported 40 potential gaps and the direct video scan reported none. An import can remain unresolved for an unused path. A crash on an indirect call may never appear in this scan. Report the first failing stage and test the smallest relevant component before a live launch.

## Source map

| Start here | What to inspect |
| --- | --- |
| [Launcher.swift](Launcher.swift), [prepare.py](prepare.py), [build.sh](build.sh) | Local layout, dependency checks, signing and child process |
| [inventory.py](inventory.py), [startup.py](startup.py) | Missing imports, direct call paths and offline batch |
| [main.c](mac32/src/main.c), [legacy.m](mac32/src/legacy.m) | Guest input fixtures and key manager |
| [quickdraw.m](mac32/src/quickdraw.m), [movie_events.inc](mac32/src/movie_events.inc), [window32.inc](mac32/src/window32.inc) | Carbon controls, windows and input routing |
| [movies.inc](mac32/src/movies.inc), [movie_timing.inc](mac32/src/movie_timing.inc), [movie_pixels.inc](mac32/src/movie_pixels.inc) | Video handling and component tests |
| [objc.m](mac32/src/objc.m), [studio_targets.inc](mac32/src/studio_targets.inc) | Cursor lifetime and rendering targets |
| [audio.c](mac32/src/audio.c), [apple.m](mac32/src/apple.m) | Callbacks, conversion and host services |

Further references include the [base game manual](https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/7900/manuals/manual_english.pdf?t=1447351040), the [old AGL definitions](https://github.com/phracker/MacOSX-SDKs/blob/master/MacOSX10.6.sdk/System/Library/Frameworks/AGL.framework/Versions/A/Headers/agl.h) and [Apple’s audio converter reference](https://developer.apple.com/documentation/audiotoolbox/audioconverterfillcomplexbuffer(_:_:_:_:_:_:)).
