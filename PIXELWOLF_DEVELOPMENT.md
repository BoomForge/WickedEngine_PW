# Pixelwolf Editor v0.2

Personal Linux/Vulkan game editor based on Wicked Editor. The first playable test is a first-person room. Gameplay lives in editor-side modules with a separate runtime. No engine-core changes or external game assets.

## Start a project in v0.2

Open Pixelwolf Editor and choose a project folder in Artist layout. Keep reusable files under Assets and save a first scene under Scenes. Place a model, assign a material, add lighting, then save and reopen. Test one prefab and a Play/Stop cycle before scaling up. Keep versioned copies of scenes and source assets. For terrain, read [streaming and weather checks](#v02-streaming-and-weather-checks) before painting.

## Current direction

Gameplay development is paused. Preserve the component framework, first-person controller, inspector, test room and Play/Stop. Do not add gameplay features until explicitly instructed. The [artist workflow audit, layout and roadmap](PIXELWOLF_EDITOR_AUDIT.md) are approved for implementation.

Completed milestones on pixelwolf-editor include the native baseline and scripts (a73bbb32), gameplay and scene integration (f807a8be), launcher and documentation (ee8c7249), and visible test room and Play controls (f5d52e80). The subsequent audit covered startup through scene reuse and reproduced a merge that cleared unsaved state without adding history. Milestone df7223cd fixes the merge and records one undo step per import. The native regression run verified relative scene paths, undo and redo, missing input, failed writes, background tab merges and save/reopen. Save As keeps the tab open pending confirmation. Close it again after saving.

## Build and launch

From `/mnt/storage/Projects/PixelwolfEditor` on PiHard, use GCC with C++17, CMake 3.19+, Ninja, SDL2 and a working Vulkan desktop. With the Ubuntu SDL2 runtime installed and no development package, the build script downloads and extracts the Ubuntu headers locally under `build/deps`. Alternatively install `libsdl2-dev` normally.

```sh
scripts/build.sh
scripts/install-launcher.sh
scripts/launch.sh pixelwolf-room
```

Run `scripts/build.sh` again after edits. It configures Release and builds only the Editor target with three jobs. Use `JOBS=2 scripts/build.sh` if memory is tight. CMake discovers new Editor/*.cpp files. Binary, config, fonts, logs and shader cache live in ignored `build/Editor/`. The launcher changes to this directory so relative content and shader paths work. Keep the checkout in place.

Use **Pixelwolf Editor** in Applications or `scripts/launch.sh` for normal editing. The installer writes only the user's pixelwolf-editor.desktop entry. Reinstall after moving the repository. The launcher defaults to SDL X11 (XWayland on PiHard) and seeds VSync off for fresh configs because synchronized presentation slowed tests to about one frame per second. Existing settings are preserved. Let shader compilation finish on first launch.

## Artist workspace

The Artist layout (a15325cc) opens by default. Wicked's scene tabs, file commands, Play/Stop and advanced tools remain. **Window → Classic layout** restores the combined tree and properties. Use **Window → Reset layout** to return to Artist defaults. When the screen is short, open **Assets** manually. Advanced side panels temporarily replace the hierarchy and shelf.

1. **Project** accepts a folder path or recent folder. Create project folders adds Scenes and Assets/{Models,Textures,Materials,Prefabs}. The project is a browser root. Save scenes to the desired folder explicitly. Import reads files in place. Keep external files and sidecars together.
2. **Assets** starts with bundled Content. Search by filename, type or folder. Use **Window → Refresh assets** after external changes. Click a scene for a new tab or drag it to merge. Click a model to import or drag it onto geometry. The box marks the drop point. Empty space uses the ground plane or a point ahead of the camera. Escape cancels a drag.
3. **Hierarchy → + Create** adds entities. Use Select, Move, Rotate, Scale, Global/Local and Duplicate above the viewport. Choose Free, Grid or Surface. Grid spacing is in metres. Ctrl and Shift retain Wicked's temporary snapping. Undo and Redo use the current tab's history, including selection changes.
4. Select a mesh surface. In **Surface**, choose a material or shader, enter roughness and metallic values, or click a map slot. Drag textures from Assets onto Base color, Normal, Surface or Emission. Clicking an image tile creates a sprite. Choose **Edit shared** to affect other users or **Make unique** for an independent material. The full Wicked material editor remains available.
5. **World** opens terrain, vegetation, sky and weather, light creation and painting controls. **Save prefab** writes the selection and descendants to a new Assets/Prefabs/*.prefab.wiscene. Choose a project first. Place independent copies from the Prefabs filter. Source edits do not propagate.

Editor/ArtistWorkspace.* manages layout and shortcuts, ArtistBrowser.cpp manages folders and placement, ArtistPreview.* draws lightweight geometry previews, ArtistSurface.cpp edits materials and ArtistPrefab.cpp serializes selections. Editor.cpp handles tab-specific import history. PixelwolfFiles.h checks save writes. The engine core is unchanged.

### Import history and embedded textures

Placing a model records the imported entities and holds references to their loaded resources in the same tab's history entry. An undo can remove the last scene reference to an embedded GLB texture. Keeping the resource in history lets redo restore the material binding and lets Save with **Embed resources** carry the texture into the scene. Discarding the history entry releases its resource references.

On Linux Vulkan, the asset placement regression indexed 1,664 models from a local seven-pack library and placed ten samples at 1280 × 720 and 1920 × 1014. It exercised Artist and Classic layouts, cross-pack search, a model preview, simulated drag cancellation and placement, undo/redo, and test-room Play/Stop. A separate editor process reopened the saved scene and loaded the embedded textures. Individual placement was sampled across packs.

### Artist workflow verification

Verified the installed Applications entry at 1920×1014 and the compact layout at 1280×720 on the GTX 1660. The disposable SDL/Vulkan harness passed 33 checks at 1280×720 and twice at 1920×1014. They covered layout switching, directional light creation, duplication, project creation, search, an OBJ preview, Escape cancellation without history changes, mouse placement, shared material protection and editing, Make unique, texture assignment, independent prefab placement, undo/redo, save/reopen with the player component, and Play/Stop. Mouse placement used injected SDL events. Other checks included direct editor commands. Some timed desktop runs stalled or missed input. Both repeat desktop passes used Wicked's alwaysactive argument to keep updates running during automation. The normal launcher retains focus handling.

A development version lost the Vulkan device while rendering automatic scene previews. The replacement samples model vertices without creating a render path per file.

- Small OBJ, GLB, glTF and VRM files below 8 MiB get approximate geometry previews. A matching PNG overrides them. Other models and scenes without previews can show icons. Previews load one per frame with a 24-entry cache.
- See [material and prefab integrity](#material-and-prefab-integrity) for supported dependencies and drop pivots. Verify animation playback and custom links on a small copy before building a library. Use trusted project folders.

### Large projects and texture previews

Search uses filenames and folder IDs indexed when opening or refreshing the project. The initial recursive scan remains synchronous. Use **Window → Refresh assets** after adding or replacing files.

PNG, JPEG, BMP, TGA, HDR and model PNG sidecars use one standard worker job at a time. The browser uploads 128 × 128 RGBA previews and keeps visible tiles in its 24-entry cache. Files over 32 MiB, images over 16,777,216 pixels and failed decodes show icons. Assigning a map or creating a sprite still uses the source file. HDR is limited to 8,388,608 pixels. DDS previews read a single mip of the first face, capped at 512 KiB. Unsupported formats or oversized mip levels keep an icon. Scenes use embedded thumbnails.

On 27 December 2026 a disposable Release Vulkan harness on the GTX 1660 scanned 20,000 OBJ placeholders across 100 folders and 30 solid 2048 × 2048 RGBA PNGs. Over 50 filters, mean filename search fell from 2.94 to 0.25 ms and a folder-filtered miss from 13.68 to 0.07 ms. Scan time was 79 ms before and 74–85 ms after. For 24 PNGs the sum of texture descriptor sizes fell from 512 to 1.5 MiB. This excludes driver overhead and temporary CPU decoding memory.

The test covered a matching folder, refresh during a pending preview, cache eviction, PNG/JPEG/BMP/TGA decoding, corrupt input and an oversized image. The first profiling runs stopped at the test room save prompt. A blank scene repeat exited cleanly. All 33 workspace checks passed at 1280 × 720 and 1920 × 1014, including placement, texture assignment, save/reopen and Play/Stop. Both launch methods opened on Vulkan. See the v0.2 measurements below.

### Undo and redo for artist tools

Advanced Light (8 sliders) and Material (33 sliders) use Editor/ArtistHistory.h. Each changed drag records the original values per distinct target and updates one final value in that tab's history. Undo and redo resolve entity IDs and invoke the same setters. No change to the saved scene format. PaintToolWindow commits pending strokes on release and before tab changes, save, close checks, history actions and Play. Terrain material painting records the layer count before adding a layer.

To check a build, select two lights with different intensities. Drag Intensity, undo once and check each original value. Redo, then make a second drag and undo it independently. Repeat with two materials and Roughness. In World → Paint and sculpt, use a stabilizer above one, sculpt a mesh, release and immediately undo. Paint a new terrain layer, undo and redo. Check a second tab's history and cancel closing the dirty scene.

Release checks on PiHard used disposable scenes and SDL mouse events. Light intensity, material roughness, sculpting, Graphics, Camera and layout reset passed at 1280×720 and 1920×1014. Cancel kept the dirty scene open. A 25-chunk terrain test with generation paused between frames verified a new painted layer, restored layer count and pixel sum on undo, redo and tab isolation. The slider tests sampled intensity and roughness. Two fast asset-drag runs missed the press. With slower injected input the 33 workspace checks passed at both sizes, including Play/Stop. The Ubuntu menu entry launched on the GTX 1660.


### Texture and terrain strokes

Texture paint creates a private PNG binding on the first sample of each stroke. Hovering leaves empty slots alone. Materials in other tabs can keep the same source image. Objects using the same material in one scene still share edits. Use **Make unique** first to isolate a surface. Select the painted subset and slot, click **Save Texture** after the final stroke, then save the scene with embedded resources. Undo restores the previous name and resource, including an empty slot. Redo restores the painted version. Each tab retains GPU textures until the corresponding history entries are discarded.

The terrain generator can add chunks on a worker thread. Editing or restoring layers synchronizes with a busy batch through Wicked's Generation_Cancel. The next scene update continues generation. This can briefly delay a stroke. History skips missing targets and restores surviving chunks individually. It does not recreate streamed-out chunks or preserve painting through a full terrain regeneration.

Release Vulkan checks on 27 December 2026 passed at 1280 × 720 and 1920 × 1014 on the GTX 1660. The disposable SDL harness waited for 25 initial chunks and aimed the camera near a corner after tab setup. Increasing generation radius during the drag grew the map to 65 chunks. Four chunks changed in one undo step. CPU layer arrays matched on undo and redo. Temporarily hiding the first chunk ID verified that the remaining targets restored correctly. The v0.2 streaming pass below covers camera-driven eviction. Long-running generation remains untested.

Two tabs started with the same GPU texture. Painting produced distinct pixel readbacks. Interleaved undo, redo, a second stroke and replacing a redo branch preserved each tab's resources. An empty slot stayed empty on hover and after undo. Save Texture, undo, redo and scene serialization restored a 1024 × 1024 texture on in-process reopen. The workspace, slider and sculpt tests passed at both sizes. Cancel kept a dirty scene open, and the menu and script launched successfully.

### Lighting, weather and closing tabs

- In **Light**, select directional lights and drag a cascade distance. The edit affects lights with that cascade index. Keep distances increasing. Add appends a cascade based on each light’s last distance. Remove skips lights missing that index. Each drag, add or removal uses one undo step.
- In **World → Sky and weather**, edits apply to the inspected weather entity. Fog, sky, rain, cloud and ocean sliders use the scalar history path. Compound edits such as wind, colours, toggles and presets use snapshots. Primary weather changes restore the component order. Map file callbacks ignore a changed tab or target. History remains editor-only.
- Closing a dirty named scene asks whether to save. **Yes** closes after a successful write, **No** discards changes and **Cancel** keeps the tab. A failed write keeps the dirty scene. Closing a named background tab preserves the active scene and selection. For an untitled scene, **Yes** opens Save As. Close the tab again after saving.

On 27 December 2026 the disposable SDL/Vulkan harness passed 23 checks at both 1280 × 720 and 1920 × 1014. Two directional lights started at 800 and 900. A drag, undo, redo, another drag and cascade add/remove restored their values and counts. Weather checks covered Fog Start on the second entity, Height Fog, primary ordering, the Night preset, scene save/reopen and tab isolation. All 73 scalar bindings were compared with the original field assignments. The native close dialog was tested with a named background tab. Reopening the file verified the saved and discarded values. Cancel and a failed write retained the dirty tab. Coverage sampled the sliders and did not include weather map file dialogs, touch gestures or the untitled file picker.

The Light and Material sliders, sculpting, terrain layers and cross-tab texture checks passed at both sizes. The first desktop workspace run stopped Play as a separate launcher test took focus. Two isolated desktop runs and the compact run passed all 33 checks. Both the script and Applications entry started on the GTX 1660.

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

### Material and prefab integrity

The Mesh material list and Artist Surface record the affected subset across LODs. Undo restores each original binding. Confirm changes to shared meshes or isolate the object first. Prefab export includes mesh, material, armature, bone and animation data. Include targets of external animation, IK and player links in the selection. Check custom component links separately. A group drops at the mean of its selected root origins.

The disposable Vulkan run checked material assignment and replay, parent detachment, player link remapping and rejection, multi-root placement, undo/redo, scene reopening and a bundled character with 113 bone transforms. This checks rig structure, not animation playback.

### v0.2 browser measurements

Refresh during a decode intermittently stalled on the low-priority queue. Six consecutive runs with one normal worker job at a time passed refresh and eviction. A 20,030-entry fixture scanned in 82–111 ms with search averaging 0.21–0.29 ms per run. A second fixture with 80 hard-linked copies of bundled content indexed 18,800 entries in 115–162 ms. These local repeated files do not measure a cold scan of a unique production library.

The 24 cached RGBA tiles used 1.5 MiB of pixel data. Checks covered HDR, both .png and .PNG model sidecars, a truncated DDS, orb, footprint and sky. The 32 MiB sky produced a 64 KiB preview. Source assets remain separate from thumbnails.

### v0.2 streaming and weather checks

Before sculpting or painting, position the camera over the area and turn off **Terrain → Center to Cam**. Keep Generation Distance unchanged. Center to Cam and Removal each support undo and redo. Re-enabling camera tracking with Removal on can permanently delete manual edits on distant chunks. Undoing the toggle cannot recover deleted terrain. Leaving Removal off while following the camera can increase memory use.

A Vulkan test moved the camera from x=30 to x=1000. With the center fixed, all 25 original chunks retained their layers. After restoring tracking they were evicted. Returning generated new chunks. Undo and redo skipped the old IDs and preserved the new pixels.

A callback harness exercised all 73 scalar weather controls with undo/redo, both wind controls, ten toggles, ten colour targets, six presets and ocean reset. A local chooser stub supplied sky, LUT and two cloud maps, checked removal and history, cancelled untitled Save As, then saved and reopened the scene. This covers editor callbacks independently of desktop file picker interaction. Native named close prompts passed save, discard, cancel and failed write. The first simulated save click missed the prompt and passed on an isolated repeat.

### v0.2 release verification

Release build on Linux Vulkan, GeForce GTX 1660, 27 December 2026. About shows Pixelwolf v0.2 alongside the upstream Wicked version. Both the launch script and installed menu entry opened and closed successfully. No device loss or Vulkan validation errors appeared in the regression logs.

| Disposable SDL checks | 1280 × 720 | 1920 × 1014 |
| --- | ---: | ---: |
| Layout, assets, placement, materials, prefabs and Play/Stop | 33 | 33 |
| Inspector history, sculpt and layout reset | 13 | 13 |
| Live terrain generation and layer history | 33 | 33 |
| Texture history across tabs | 17 | 17 |
| Lighting and weather | 23 | 23 |
| Painted scene persistence | 9 | 9 |
| Total passed | 128 | 128 |

The separate merge suite passed nine checks. A 24-session room run verified capture release, camera and scene restoration and no remaining editor characters. It also exercised component removal and addition, undo/redo, saved settings and links, forward motion, gravity, collision and mouse look. Native untitled Save As cancellation preserved the dirty scene when the isolated Zenity window closed. The first desktop portal test timed out. Successful path selection and weather map choices used simulated file picker responses.

To repeat the regression, use disposable scenes under build, follow the Artist workspace and Play procedures at both sizes and repeat the history, browser, streaming and close checks above. Review the Vulkan log after each run. Test harnesses, logs and fixtures are local build artifacts. This was a short regression run. Extended memory testing, touch input, production-scale unique asset libraries and animated prefab playback remain unverified.
