# The Movies on Apple Silicon

A community-maintained compatibility runtime for the **32-bit Mac port of The Movies: Superstar Edition**. The goal is to let people keep using their own Mac copies, understand the fixes and improve the parts that still get in the way of making movies.

**1.5.1 input fix** Advanced Movie Maker could exit while selecting a shot set. The host now supplies the two missing timing calls. The original double-click detector passed quick and expired click tests. [Test details and limits](COMPATIBILITY.md#advanced-movie-maker-timing-in-151).

**What works today** On an M4 Pro running macOS 27.3.1, the local 1.5 runtime reached the original studio. The camera moved, actor candidates had animated faces, and music, button sounds and birds were audible. Applicant dragging remains unreliable. If a script snaps back, [check its phase](COMPATIBILITY.md#why-a-project-can-snap-back). [Read the engineering log](COMPATIBILITY.md) for test details.

**Important reproduction limit** The local gameplay test used a separately modified copy. Its main executable and ZonicLib differed from the untouched installation. The earlier unmodified copy stopped at a disc prompt. This repository includes no game, disc image, game patch, key, assets or saves. We have not verified that a stock installation can reach gameplay. Please use your own authorized copy and its normal licensing path. A clean build of this public source passed the component tests. It has not had a separate end-to-end gameplay run.

[Build and test](#build-the-runtime) · [Fixes and unresolved calls](COMPATIBILITY.md) · [Contribute](CONTRIBUTING.md) · [Roadmap](ROADMAP.md)

## How it runs

The game still contains i386 code. The launcher runs an x86_64 host built from [Boris Khesin’s mac32](https://github.com/Shagulka/mac32/tree/dcfed5b9ad1ca1356bddd39ac6a26e564d536c28) under Rosetta. mac32 manages the 32-bit address space, translates the guest code and adapts calls to macOS. The Movies-specific changes cover Carbon controls, QuickTime playback, QuickDraw, OpenGL, audio and input. The launcher gives the game an isolated profile.

## Build the runtime

You need an Apple Silicon Mac with working Rosetta, Xcode Command Line Tools with a macOS SDK, Git, Python 3.9+ and a logged-in desktop session. The game checks also need `/usr/bin/sandbox-exec`. The project uses legacy APIs. Other macOS versions and Intel Macs have not been verified. Use a local directory outside cloud sync. Run as a regular user.

1. Download **mac32-0.1-macos.zip** from the [upstream v0.1 release](https://github.com/Shagulka/mac32/releases/tag/v0.1). Keep it zipped. The helper verifies the archive and each of six libraries. It does not install software globally.
2. In Terminal, run the following from a directory where you keep development projects.

```sh
git clone https://github.com/Hax0rgurl/The-Movies-Mac.git
cd The-Movies-Mac
python3 -B prepare.py "$HOME/Downloads/mac32-0.1-macos.zip"
bash build.sh
```

The first build needs no game. It signs both local bundles with ad hoc signatures and runs the guest self-test. Look for `test_flat(5) = 6`, `test_nested(5) = 13`, `test_deep(3) = 104` and a final pass. The release archive SHA-256 is `66c3205ad100d76ee4db5fb1cc69ffe910bcd5a384bb0a3cab3ebeef05af3ef2`. The guest libraries are pinned because the Apple linker used for this work could not produce the required i386 binaries.

## Use your own Mac installation

1. Keep your original folder at `/Applications/The Movies - Superstar Edition`. It should contain `The Movies - Superstar.app` and `MoviesData.dmg`. Back up your saves separately. Keep original media available.
2. Using Finder, **copy** your game app into `isolated-test/` in the checkout. Keep the name `The Movies - Superstar.app`. Leave the data link created by `prepare.py` in place. Never put game files under source control.
3. If `/Volumes/MoviesData` is absent, mount your image read-only. The launcher also tries this on a normal launch. Check that the mounted volume belongs to your game.

```sh
hdiutil attach -readonly -nobrowse -noautoopen "/Applications/The Movies - Superstar Edition/MoviesData.dmg"
```

4. Run `bash build.sh --check` from the checkout. This runs guest components, including graphics and audio tests, without entering the game. It expects the English 1.0 layout, four intro movies and the original installed application for the Finder icon test.
5. Double-click **The Movies.app** in the checkout and select Play. Keep the app there beside `mac32/`, `home/` and `isolated-test/`. You can pin the app to the Dock from Finder. The public build resolves paths relative to its launcher. Do not relocate that launcher alone.

The launcher restricts guest writes to `home/`, denies network access and child processes, and captures a short diagnostic tail at `home/last-launch.txt` on exit. The offline tools also run native code and guest test functions. Only use trusted local software. These experimental tools are not a security boundary for untrusted downloads. Do not disable macOS protections. If a disc or activation prompt appears, follow the publisher’s instructions. Record the result and stop on a repeated prompt.

## Getting involved

The most useful contributions right now are reproducible trackpad tests, clean-disc results, audio checks and small, reviewable fixes. See [how to file a report](CONTRIBUTING.md) and the [issue tracker](https://github.com/Hax0rgurl/The-Movies-Mac/issues). No game files are needed to contribute to the build or documentation.

## Credits and license

Unofficial preservation project initiated and tested by **Hax0rgurl**, with AI-assisted engineering and documentation. The original game and Mac port belong to their respective rights holders. No affiliation with the original developers or publishers is implied.

The modified runtime and new project code are distributed under [GPL version 3 or later](COPYING). See [upstream notice](mac32/NOTICE), [modifications](COMPATIBILITY.md) and the [Steamworks.NET notice](mac32/third_party/LICENSE-Steamworks.NET.txt) for the upstream interface metadata. The separate upstream guest dependency has its own [source and notices](https://github.com/Shagulka/mac32/tree/dcfed5b9ad1ca1356bddd39ac6a26e564d536c28/guest). No license to game content is granted by this project.
