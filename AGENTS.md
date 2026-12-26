# Pixelwolf Editor

Gameplay development is paused until explicit instruction. Preserve v0.1. Read PIXELWOLF_EDITOR_AUDIT.md and the artist layout and roadmap have been approved. Keep the engine core unchanged during this work.

- Work in this checkout on `pixelwolf-editor`, tracking `origin/pixelwolf-editor`. Check status, remotes and existing changes first. Keep master clean. No force pushes, destructive resets or automatic upstream merges. Commit and push tested milestones. Preserve attribution and licences. Never stage private assets, secrets, caches or build products.
- Extend Wicked's editor with native GUI and existing rendering, ECS, input, character, scripting, physics and asset systems. Investigate existing functionality first. Keep game data reusable, editor logic separate and engine changes minimal. Document any unavoidable core change. Preserve old scenes, editing tools and native Linux Vulkan support.
- Read PIXELWOLF_DEVELOPMENT.md before changes. Keep both documents current. Stay within the requested milestone.
- From the repository on /mnt/storage run `scripts/build.sh` (Release, three jobs, use `JOBS=2` under memory pressure). Run `scripts/launch.sh pixelwolf-room` or `scripts/launch.sh`. Reinstall the per-user menu entry with `scripts/install-launcher.sh` after moving the checkout. Do not change drivers, desktop settings or other apps.
- After meaningful changes rebuild, inspect Vulkan startup and logs, then test the affected features. For gameplay, check add/remove, undo/redo, save/reopen, movement, look, gravity, collisions and several Play/Stop cycles. Check mouse, scene and camera restoration. Smoke-test normal editing and the menu launcher. Report any unverified checks. Run `git diff --check` and inspect the staged files before committing.
