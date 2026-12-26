# Pixelwolf Editor v0.1

Personal Linux/Vulkan game editor based on Wicked Editor. The first playable test is a first-person room. Gameplay lives in editor-side modules with a separate runtime. No engine-core changes or external game assets.

## Current direction

Gameplay development is paused. Preserve the component framework, first-person controller, inspector, test room and Play/Stop. Do not add gameplay features until explicitly instructed. The [artist workflow audit, layout and roadmap](PIXELWOLF_EDITOR_AUDIT.md) are approved for implementation.

Completed milestones on pixelwolf-editor include the native baseline and scripts (a73bbb32), gameplay and scene integration (f807a8be), launcher and documentation (ee8c7249), and visible test room and Play controls (f5d52e80). The subsequent audit covered startup through scene reuse and reproduced a merge that cleared unsaved state without adding history. The first approved milestone fixes the merge and records one undo step per import. The native regression run verified relative scene paths, undo and redo, missing input, failed writes, background tab merges and save/reopen. Save As keeps the tab open pending confirmation. Close it again after saving.

## Build and launch

From `/mnt/storage/Projects/PixelwolfEditor` on PiHard, use GCC with C++17, CMake 3.19+, Ninja, SDL2 and a working Vulkan desktop. With the Ubuntu SDL2 runtime installed and no development package, the build script downloads and extracts the Ubuntu headers locally under `build/deps`. Alternatively install `libsdl2-dev` normally.

```sh
scripts/build.sh
scripts/install-launcher.sh
scripts/launch.sh pixelwolf-room
```

Run `scripts/build.sh` again after edits. It configures Release and builds only the Editor target with three jobs. Use `JOBS=2 scripts/build.sh` if memory is tight. CMake discovers new Editor/*.cpp files. Binary, config, fonts, logs and shader cache live in ignored `build/Editor/`. The launcher changes to this directory so relative content and shader paths work. Keep the checkout in place.

Use **Pixelwolf Editor** in Applications or `scripts/launch.sh` for normal editing. The installer writes only the user's pixelwolf-editor.desktop entry. Reinstall after moving the repository. The launcher defaults to SDL X11 (XWayland on PiHard) and seeds VSync off for fresh configs because synchronized presentation slowed tests to about one frame per second. Existing settings are preserved. Let shader compilation finish on first launch.

## Play and verify

1. Click **Pixelwolf Test Room** beside the scene tabs. This opens a new tab and leaves the current scene intact. If space is tight, use the large viewport **+** and choose **Test room (new tab)**. You can also launch with `pixelwolf-room`. The generated room has a floor, four walls, a pillar, an orange barrier, a point light and a selected spawn. Save as a normal .wiscene.
2. Select **Player spawn**. The inspector shows Enabled, speed (4 m/s), sensitivity (0.0025 radians per mouse count) and height (1.8 m). Use the panel X to remove it and **Add component → First-person player** to add it again. Check undo and redo. Replace speed with 6, press Enter, save and reopen in an empty tab.
3. Click **Play**. Check that you fall onto the floor, look around with the mouse, walk with WASD, stop at the barrier and can walk around it. Hold Tab to pause, release the mouse and click **Stop**. Escape also stops. Repeat and check the original camera, selection, transform, settings and mouse state.
4. For other scenes use a transform at foot level, facing local +Z. Enable **Object → Navmesh** on walkable and blocking meshes or use Wicked CPU colliders. Ordinary unmarked render meshes do not block the controller.

Left Shift-click Play keeps Wicked's last-script action. It is also the default without gameplay components. The original toolbar Stop still stops scripts.

## Implementation

- `Editor/Pixelwolf.h` and `Pixelwolf.cpp` define settings and sessions. Add a Type with a stable key, properties, defaults and a factory to Types(). Each gets its own Wicked component manager. Factories return an owned Behaviour with Update and destructor cleanup. No second ECS.
- Register managers before loading, including temporary import, undo/redo and runtime scenes. Wicked serializes them in .wiscene and entity history. Version 1 stores property names and tags 0–3 for bool, float, string and Entity. Preserve names and tag order. Missing values use defaults. SerializeEntity remaps links. Stock Wicked can skip unknown components and may discard them on resave.
- `Editor/PixelwolfInspector.*` generates Wicked GUI controls and records history. Integration points are ComponentsWindow.*, Editor.* and SDL2 focus loss in main_SDL2.cpp.
- `Editor/PixelwolfPlay.cpp` switches the existing render path to a temporary scene and camera. The copy uses Wicked's in-memory component serialization without embedding assets. Stop restores scene, camera, input and physics state and destroys the session. `PixelwolfPlayer.cpp` drives Wicked CharacterComponent. `PixelwolfRoom.cpp` generates the sample.

## Verification and limits

On 2026-12-26 the untouched eae0a223 baseline and modified Release editor built and rendered on Ubuntu with the GTX 1660 and native Vulkan. Verified the installed entry using gtk-launch and inspected its viewport. The optional denoiser was absent. No startup errors in the checked logs.

A local SDL test harness linked against the editor objects exercised removal, addition, undo/redo, inspector input, save and asynchronous reopen (speed 6), string and remapped entity round trips, WASD, look, gravity, barrier collision, Escape and clickable Stop. A 24-session run completed without a crash. Spot checks confirmed restored scene and camera pointers, unchanged spawn, released capture and no editor characters. Harness and logs are local build artifacts. Repeat the checks above after changes.

Only the first enabled player with a transform drives the camera. Runtime copies omit Lua script components to avoid starting duplicate processes in Wicked's shared interpreter. Existing standalone scripts are not sandboxed. Copying complex scenes can allocate additional mesh and simulation resources. Large scenes, long-run leak profiling, all legacy editor tools and other platforms remain unverified. Keep profiling and regression coverage on the maintenance backlog.
