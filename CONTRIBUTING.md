# Contributing

Start with one reproducible observation. A report about an unchanged installation is useful even if the only result is a disc prompt. [Open a compatibility report](https://github.com/Hax0rgurl/The-Movies-Mac/issues/new?template=compatibility.md) or propose a focused change in a pull request.

## What to share

- Give the commit, macOS version, chip, display scaling, input device, game version, language, and whether the copy was stock or previously modified.
- Say which step succeeded last. Separate a successful build, a component test, a live game action and a full session.
- Use the minimum relevant error lines. Strip names, home paths, serials, account information and private project names. Keep all game files, saves, media, proprietary code and licensing data local. Do not submit bypasses or game patches.

## Trackpad test

Use a disposable studio profile. Keep the original save safe. Start with the camera still, the game focused and a known empty Casting Office.

1. Compare a mechanical primary press with tap-to-click, then a mouse if available. Record which gesture and hand position you used. Keep zoom and rotation separate.
2. Pick up an applicant, wait for the room label and release in Create Actor. Check the roster and that the pointer lets go. Record any camera pan.
3. Check the project information on the right. Distinguish a script in progress from a finished script. Carry the finished one to Begin Casting. Note the star trail, room text and exact state before and after release. Verify the cast slots open. Check whether another project already occupies the office.
4. Separately, with a spare completed script, hover over the Star & Script Selling Facility. Record whether a price appears. Cancel unless a sale is intentional in the test profile. A hover price alone cannot establish a sale.
5. If a drop fails, record whether the icon failed to lift, moved, lost its highlight, snapped back or stayed attached. Note the last working action. Stop on a repeated failure.

Useful diagnostics include event time, device button state, guest coordinates on press and release, active window, backing scale and the visible room label. Compare the recorded event point with the later guest mouse query. Do not change game rules to force a drop.

## Testing a change

Follow [setup](README.md#build-the-runtime). Isolate a failing component first. Add the smallest regression test that would fail without the change. Run `bash build.sh` for a host-only build and `bash build.sh --check` when the local game is available. Include any skipped checks and the reason. Test live only after relevant checks pass.

Please keep each change focused. Include reproduction steps, expected outcome, observed before and after, and a rollback plan. Review `git diff --cached --stat` and `git diff --cached` for unintended files before submitting. The ignore list is a safeguard. Check your staged changes yourself. Use the project license for code you contribute and preserve upstream notices.
