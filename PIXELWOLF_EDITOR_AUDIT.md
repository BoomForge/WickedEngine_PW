# Pixelwolf artist workflow audit

26 December 2026 · Reviewed f5d52e80 · Approved roadmap · original findings before implementation

The first goal is to let an artist find a model, place it, change its surface, light the scene, save and reopen it without losing work. Preserve the native Wicked editor, advanced tools, all v0.1 gameplay and existing scene formats. Gameplay development is paused.

## Original workflow

These observations come from the editor source and the v0.1 desktop checks. The merge test below is separate. See [current controls and verification](PIXELWOLF_DEVELOPMENT.md#artist-workspace) for implementation status.

| Task | Available today | Friction and suggested change |
|---|---|---|
| Start and organise | Scene tabs, recent files, searchable entity tree, component filters, sorting and a test room. Project Creator prepares an executable, Lua startup and branding. | A blank viewport gives little guidance. The hierarchy and properties compete for vertical space. Add a working folder, recent projects and a clear New Scene action. Keep Project Creator available separately. |
| Find an asset | Content Browser sorts recent files, folders and bundled content. It reads embedded scene thumbnails and folder thumbnail.png files. | It closes after choosing an item. Left-click merges, right-click opens a tab. No project-wide asset search or consistent individual model previews. Keep the browser open with folder, type and text filters. |
| Import and place | Open and desktop drops route to existing importers including glTF/GLB, OBJ, FBX, PLY and VRM. Models can appear at the origin or in front of the camera. Opening an image creates a sprite. | Separate Open Scene, Import and Place. Preview the drop location on a surface or grid. Drop an image on a material slot to assign it. Keep Create Sprite explicit. Never execute a script just by browsing. |
| Arrange | Left-click selects, Alt-click selects the top parent, Ctrl+D duplicates. Gizmos support local/world transforms, Ctrl grid snap and Shift surface snap. Transform properties hold step sizes. Ctrl+Shift+click places clipboard copies with random yaw. | Expose active tool, axes, snap mode and step next to the viewport. Default asset placement preserves orientation. Offer randomisation separately for scattering. |
| Shade | Material Picker selects materials, Mesh assigns them by subset, Material edits shaders, presets, textures and PBR values. | Show the picked surface, assigned material and sharing count together. Offer Assign, Edit Shared and Make Unique. Start with shader, base colour, normal, roughness, metalness and emission. Keep packed maps and all shader settings accessible. |
| Shape and light | Terrain supports heightmaps, layers, procedural props and grass. Paint includes sculpting and terrain materials. Light and Weather cover lights, sky, fog, clouds, ocean and presets. | Group shortcuts under Terrain, Vegetation and Environment. Show the target terrain or weather entity and offer creation if missing. Reuse current panels and brushes. |
| Reuse a set | Clipboard hierarchy copies, scene merge and Wicked scene instantiation exist. | Add Save Selection as Prefab and place independent copies in one undoable action. Preserve hierarchy, materials and internal entity links. Defer linked updates and overrides. |
| Recover work | Per-tab history supports selection, gizmo edits, add/delete, painting and component changes. Ctrl+Z undoes and Ctrl+Y redoes. | Selection can consume an undo step. Some direct property callbacks have no visible history record. Show what Undo will change and record one edit per gesture. Verify save prompts as well as undo. |

## Original merge defect, fixed in df7223cd

On PiHard a disposable Vulkan harness called EditorComponent::Open with an absolute .wiscene path in an unsaved test room. Object count went from 7 to 14. The tab adopted the imported path, cleared its unsaved flag and retained history position -1. CheckUnsavedChanges skips the prompt when that flag is clear. Closing can lose changes and Save can target the source file. No user files were edited. The fix keeps the destination path, marks the tab dirty and adds a single import history entry.

One initial harness run using a bare relative filename aborted during load with a null-string exception. The absolute-path run completed. The new path handling passed the relative-path regression. The advanced roughness slider now passed multi-selection undo and redo. Legacy mesh assignment still warrants a separate test.

The individual asset placement pass reproduced a missing texture after undo, redo and save. The import history entry now retains the loaded resources registered by its serialized entities. See [import history and embedded textures](PIXELWOLF_DEVELOPMENT.md#import-history-and-embedded-textures).

## Approved layout reference

```text
 Project   New Scene   Open   Save   Import   Undo   Redo       Play / Stop   Window
 Scene tabs  ·  Pixelwolf Test Room
 ┌──────────────────┬───────────────────────────────────────────┬─────────────────────┐
 │ Scene            │ Select  Move  Rotate  Scale  Local  Snap  │ Inspector           │
 │ Search  + Create │                                           │ Name / Transform    │
 │                  │                 Viewport                  │ Selected surface    │
 │ Entity hierarchy │                                           │ Material / Shader   │
 │ Type filters     │ Terrain  Vegetation  Environment          │ Components          │
 │                  ├───────────────────────────────────────────┤ + Add Component     │
 │                  │ Assets   Search   Type   Folder   Import  │ Advanced            │
 │                  │ Folders  │ model · texture · prefab tiles │                     │
 └──────────────────┴───────────────────────────────────────────┴─────────────────────┘
 Selection   ·   active tool and modifiers   ·   import progress   ·   save state
```

At 1920 × 1080 start with a 240 px hierarchy, 330 px inspector and 230 px asset tray. Make all three resizable and collapsible. At 1280 × 720 start with the tray collapsed to its labelled bar. Keep the viewport central. Window exposes every existing tool, the original layout and Reset Layout. Preserve the selected entity and active scene when changing layouts. Keep the current script controls accessible separately from gameplay testing.

**Example workflow.** Open a working folder, create a scene and search for a model. Drag the thumbnail to see a placement preview. Release to select the new root, or press Escape to cancel. Drop a texture into the selected surface's Base Color slot. If a material is shared, choose the scope before editing. Duplicate, snap, add light and save. Reopen to verify positions, textures and references.

## Approved roadmap

1. **Protect work.** Separate opening in a tab from merging and importing. Preserve destination path and unsaved state. Make each import, placement and committed property edit undoable. Test failures, cancellations, tab switches during import, undo/redo and close prompts. Investigate the relative-path abort.
2. **Organise the workspace.** Split hierarchy and inspector, label common tools and expose snap settings. Add a project folder and recent folders without requiring scene conversion. Verify layout recovery, visibility at both target sizes and access to advanced tools.
3. **Find and place assets.** Extend Content Browser with search, filters, texture previews and cached model thumbnails. Load visible previews first and limit background work. Reuse importers and viewport picking. Confirm that a cancelled drop leaves no entities or history and one undo removes a complete placement.
4. **Edit surfaces and worlds.** Expose material assignments and common PBR settings, then terrain, vegetation, lighting and weather shortcuts. Verify shared versus unique edits and one undo per slider drag or brush stroke.
5. **Reuse assemblies.** Save selected hierarchies and place independent prefab copies. Verify remapped references, gameplay settings, save/reopen and undo/redo. Test normal editing and Play/Stop throughout.

### Asset browser follow-up

Roadmap step 3 now indexes uppercase filenames and folder IDs during the project scan. The browser builds small previews separately from the textures used for scene editing. Verify a project refresh during decoding, page past 24 thumbnails and confirm that assigning a texture still loads the source. See [preview limits and measurements](PIXELWOLF_DEVELOPMENT.md#large-projects-and-texture-previews).

### Paint history follow-up

The Paint Tool previously rewound one shared texture index on undo. A stroke in another tab could then replace a texture needed for redo. Texture snapshots now belong to each tab's history entry. Each target in a stroke has an end offset so a missing terrain chunk cannot shift the remaining records. See [painting and persistence](PIXELWOLF_DEVELOPMENT.md#texture-and-terrain-strokes).

### Lighting, weather and close prompts

Roadmap steps 1 and 4 now cover directional shadow cascades and the Weather inspector. Each cascade edit restores the individual lists on selected directional lights. Weather edits target the inspected weather entity. Closing a named background tab preserves the foreground scene and its selection. See [controls and verification](PIXELWOLF_DEVELOPMENT.md#lighting-weather-and-closing-tabs).

## Source notes

- Editor/Editor.cpp handles Open, CheckUnsavedChanges, scene history, clipboard placement and tabs. Editor/main_SDL2.cpp handles file drops.
- Editor/ComponentsWindow.cpp, ContentBrowserWindow.cpp, ProjectCreatorWindow.cpp, Translator.cpp and TransformWindow.cpp contain the reusable interface and transform controls.
- Editor/MaterialPickerWindow.cpp, MeshWindow.cpp and MaterialWindow.cpp separate selection, assignment and editing. TerrainWindow.cpp, PaintToolWindow.cpp, LightWindow.cpp and WeatherWindow.cpp provide world tools.
- WickedEngine/wiScene.cpp creates a temporary scene inside Scene::Instantiate. Verify custom component registration before adopting that path. Editor/Pixelwolf.cpp already shows how to copy into a registered scene without engine changes.

### v0.2 material and prefab pass

Mesh and Surface now share assignment history. Prefab export follows rig dependencies and validates external links. See [coverage and placement](PIXELWOLF_DEVELOPMENT.md#material-and-prefab-integrity).

### v0.2 asset browser pass

The browser now limits DDS reads and supports uppercase PNG sidecars. A repeated refresh test exposed stalled low-priority work. The single standard worker job passed six runs. See [fixture sizes and limitations](PIXELWOLF_DEVELOPMENT.md#v02-browser-measurements).

### v0.2 terrain, weather and save pass

Terrain streaming controls now mark the scene dirty and support undo. Fixed-center editing, eviction, weather callbacks, map history and save outcomes are covered in [streaming and weather checks](PIXELWOLF_DEVELOPMENT.md#v02-streaming-and-weather-checks). Manual edits remain tied to resident terrain chunks.

### v0.2 release preparation

All four final artist workflow passes are recorded on pixelwolf-editor. About identifies the fork separately from Wicked. The two-size Vulkan regression passed 128 checks per size. See [release verification](PIXELWOLF_DEVELOPMENT.md#v02-release-verification) for additional tests, remaining limitations and the manual repeat procedure. The v0.1 gameplay framework and engine core are unchanged.
