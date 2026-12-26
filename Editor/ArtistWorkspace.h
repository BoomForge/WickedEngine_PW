#pragma once
#include "wiGUI.h"
#include "wiJobSystem.h"
#include <filesystem>
#include <map>

class EditorComponent;

// Editor-owned controls only. Scene data stays in Wicked component managers.
class ArtistWorkspace
{
	using Button = wi::gui::Button;
	using Combo = wi::gui::ComboBox;
	using Field = wi::gui::TextInputField;
	using Window = wi::gui::Window;
	using Entity = wi::ecs::Entity;
	using Path = std::filesystem::path;

	EditorComponent& e;
	Window tools, hierarchy, shelf, project;
	Combo windows, create, world, snap, recent, kinds, folders;
	Button undo, redo, duplicate, axes, assets, import, choose, use, make, prev, next, prefab;
	Button modes[4];
	Field step, directory, search;
	wi::gui::Label status, page, instructions, heading;
	bool hierarchyOpen = true, assetsOpen = false;
	float treeHeight = 300;
	void SetLayout(bool enabled);
	void Command(int index);
	void World(int index);

	enum Kind { All, Model, Texture, SceneFile, Prefab };
	struct Item
	{
		Path path;
		Kind kind;
		std::string searchName;
		uint64_t folder;
	};
	struct Tile
	{
		Button button;
		wi::gui::Label label;
		int index = -1;
	};
	Tile tiles[12];
	Path root;
	std::vector<Item> items;
	std::vector<int> matches;
	std::map<Path, wi::Resource> thumbnails;
	wi::jobsystem::context previewJob;
	Path pendingPreview;
	std::vector<uint8_t> previewPixels;
	int first = 0, columns = 0;
	bool redraw = true;
	int drag = -1;
	uint64_t dragTab = 0;
	bool dragMoved = false;
	XMFLOAT2 start = {};
	void CreateBrowser();
	void ImportFiles();
	void SetProject(const Path&, bool createFolders);
	void Scan();
	void Filter();
	void LayoutBrowser(float width);
	void UpdatePreview();
	void Drag();
	void Release();
	void UseAsset(int index);
	void SavePrefab();

	Window surface;
	Combo assignment, shader;
	Button unique, shared, slots[4];
	Field roughness, metallic;
	Entity owner = 0, mesh = 0, material = 0;
	int subset = -1;
	bool editShared = false;
	size_t references = 0;
	void CreateSurface();
	void AssignTexture(int slot, const std::string& path);
	void EditMaterial(std::function<void(wi::scene::MaterialComponent&)> change);
	void MakeUnique();
public:
	explicit ArtistWorkspace(EditorComponent& editor) : e(editor) { previewJob.priority = wi::jobsystem::Priority::Low; }
	~ArtistWorkspace()
	{
		// SDL shuts the worker pool down before destroying the editor.
		if (!wi::jobsystem::IsShuttingDown())
			wi::jobsystem::Wait(previewJob);
	}
	bool enabled = false;
	bool duplicateRequested = false;
	float left = 0, bottom = 0;
	float Top() const { return enabled ? 36.f : 0.f; }
	bool CancelDrag()
	{
		if (drag < 0)
			return false;
		drag = -1;
		dragMoved = true;
		return true;
	}
	void Create();
	void Layout();
	float Inspector(float width, float y);
};
