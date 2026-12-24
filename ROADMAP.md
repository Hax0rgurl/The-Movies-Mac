# What to build next

The first goal is reliable control of the existing Mac game. These are proposals. The current repository contains no new game, AI player, finished mods or HD asset pack.

## 1. Make a trackpad usable

Start with [the input test](CONTRIBUTING.md#trackpad-test). Separate primary drag, secondary click, two-finger scroll, camera pan and zoom. Preserve ordinary mouse behavior. Keep cursor position stable through focus loss, window movement and different backing scales. A successful test ends with a new actor on the roster and the pointer released, including after cancellation.

## 2. Improve the picture without breaking the UI

First compare the existing 800 × 600 logical render with a 1080p output. Test text, control hit areas, alpha, actor lighting and the 4:3 safe area. Preserve aspect ratio. Treat output resolution, UI scale and texture detail separately. Try 4K only after measuring frame time, texture memory, loading time and seams. A larger window cannot recover missing texture detail. Start with a small pack of original or properly licensed replacement textures that can be turned off.

## 3. Open the game to mods

Design a versioned local manifest with supported game versions, file hashes, override order, conflict reporting and a way to launch with all mods off. Keep original assets read-only. Prove it with an original texture, a configurable camera control preset and a small optional gameplay rule. Require reversible changes and a separate test profile before experiments with saves. The original engine still has 32-bit limits.

## 4. Give movie-making tools a stable interface

First test the existing movie editor, save, reload and export. Then propose a documented local shot list with actors, set, action, camera, duration and dialogue references. Build a validator and a dry run before adding commands. Human and optional AI tools should use the same inspectable format. Keep file access narrow and require user intent before writes, network requests or spending.

## 5. A future original movie-studio game

Explore an independently authored, modifiable simulation with original assets, UI and rules. Keep formats, editor tools and documented interfaces reusable. The compatibility runtime hosts an existing program. It does not contain that program’s engine source.
