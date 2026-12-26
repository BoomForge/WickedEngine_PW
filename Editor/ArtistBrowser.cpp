#include "stdafx.h"
#include "ArtistWorkspace.h"
#include "ArtistPreview.h"

using namespace wi::gui;
using namespace wi::scene;
using namespace wi::ecs;
namespace fs = std::filesystem;

void ArtistWorkspace::CreateBrowser()
{
	using Controls = Window::WindowControls;
	shelf.Create("Assets", Controls::RESIZE_TOP | Controls::DISABLE_TITLE_BAR);
	shelf.SetSize({700,230});
	e.GetGUI().AddWidget(&shelf);
	project.Create("Project folder", Controls::CLOSE);
	project.SetSize({540,240});
	e.GetGUI().AddWidget(&project);
	instructions.Create("Enter a folder path. Create adds Assets and Scenes folders.");
	instructions.SetSize({505,30});
	instructions.SetPos({10,6});
	project.AddWidget(&instructions);
	directory.Create("");
	directory.SetSize({505,28});
	directory.SetPos({10,42});
	directory.SetCancelInputEnabled(false);
	project.AddWidget(&directory);
	recent.Create("");
	recent.SetSize({478,26});
	recent.SetPos({10,80});
	recent.SetInvalidSelectionText("Recent folders");
	recent.OnSelect([this](EventArgs a) { directory.SetValue(a.sValue); });
	project.AddWidget(&recent);
	use.Create("Use folder");
	use.SetSize({185,30});
	use.SetPos({10,120});
	use.OnClick([this](EventArgs) { SetProject(directory.GetCurrentInputValue(), false); });
	project.AddWidget(&use);
	make.Create("Create project folders");
	make.SetSize({240,30});
	make.SetPos({207,120});
	make.OnClick([this](EventArgs) { SetProject(directory.GetCurrentInputValue(), true); });
	project.AddWidget(&make);
	project.SetVisible(false);
	choose.Create("Project");
	choose.OnClick([this](EventArgs) { project.SetVisible(true); });
	tools.AddWidget(&choose);
	import.Create("Import");
	import.SetTooltip("Bring models into this scene. Images are created as sprites. Files stay in place.");
	import.OnClick([this](EventArgs) { ImportFiles(); });
	tools.AddWidget(&import);

	search.Create("");
	search.SetDescription("Search  ");
	search.SetCancelInputEnabled(false);
	search.OnInput([this](EventArgs) { Filter(); });
	search.OnInputAccepted([this](EventArgs) { Filter(); });
	shelf.AddWidget(&search);
	kinds.Create("");
	for (auto kind : {"All types","Models","Textures","Scenes","Prefabs"})
		kinds.AddItem(kind);
	kinds.OnSelect([this](EventArgs) { Filter(); });
	shelf.AddWidget(&kinds);
	folders.Create("");
	folders.SetFixedDropWidth(250);
	folders.OnSelect([this](EventArgs) { Filter(); });
	shelf.AddWidget(&folders);
	prev.Create("<");
	prev.OnClick([this](EventArgs) { first = std::max(0,first-columns); redraw = true; });
	shelf.AddWidget(&prev);
	next.Create(">");
	next.OnClick([this](EventArgs) { first += columns; redraw = true; });
	shelf.AddWidget(&next);
	page.Create("");
	shelf.AddWidget(&page);
	status.Create("");
	shelf.AddWidget(&status);
	prefab.Create("Save prefab");
	prefab.SetTooltip("Save the selected hierarchy as an independent .prefab.wiscene");
	prefab.OnClick([this](EventArgs) { SavePrefab(); });
	shelf.AddWidget(&prefab);
	for (auto& t : tiles)
	{
		auto& b = t.button;
		b.Create("");
		b.font.params.size = 28;
		b.OnDragStart([this,&t](EventArgs) {
			drag = t.index;
			dragTab = e.GetCurrentEditorScene().id;
			auto p = wi::input::GetPointer();
			start = {p.x,p.y};
			dragMoved = false;
		});
		b.OnDrag([this](EventArgs) { Drag(); });
		b.OnDragEnd([this](EventArgs) { Release(); });
		b.OnClick([this,&t](EventArgs) {
			if (!dragMoved && t.index >= 0)
				UseAsset(t.index);
		});
		shelf.AddWidget(&b);
		t.label.Create("");
		t.label.font.params.size = 12;
		shelf.AddWidget(&t.label);
	}

	auto& section = e.main->config.GetSection("artist");
	for (int i = 0; i < 6; ++i)
	{
		auto path = section.GetText(("folder"+std::to_string(i)).c_str());
		if (!path.empty())
			recent.AddItem(path);
	}
	recent.SetSelectedWithoutCallback(-1);
	std::error_code ec;
	root = section.GetText("root");
	if (!fs::is_directory(root,ec))
		root = fs::absolute("../Content",ec).lexically_normal();
	directory.SetValue(root.string());
	Scan();
}

void ArtistWorkspace::ImportFiles()
{
	wi::helper::FileDialogParams params;
	params.description = "Models and sprites";
	params.extensions = wi::resourcemanager::GetSupportedImageExtensions();
	for (auto ext : {"glb","gltf","fbx","obj","ply","vrm"})
		params.extensions.push_back(ext);
	uint64_t tab = e.GetCurrentEditorScene().id;
	wi::helper::FileDialog(params, [this,tab](std::string path) {
		wi::eventhandler::Subscribe_Once(wi::eventhandler::EVENT_THREAD_SAFE_POINT,
			[this,tab,path](uint64_t) {
				if (!e.session && tab == e.GetCurrentEditorScene().id)
					e.Open(path);
			});
	});
}

void ArtistWorkspace::SetProject(const Path& path, bool createFolders)
{
	std::error_code ec;
	if (path.empty())
		return;
	auto dir = fs::absolute(path,ec).lexically_normal();
	if (createFolders && !ec)
	{
		for (auto folder : {"Assets/Models","Assets/Textures","Assets/Materials","Assets/Prefabs","Scenes"})
		{
			fs::create_directories(dir/folder,ec);
			if (ec)
				break;
		}
	}
	if (ec || !fs::is_directory(dir,ec))
	{
		instructions.SetText("Cannot use this folder. Check the path and permissions.");
		return;
	}
	root = dir;
	auto& section = e.main->config.GetSection("artist");
	section.Set("root", root.string().c_str());
	std::vector<std::string> paths{root.string()};
	for (int i = 0; i < recent.GetItemCount() && paths.size() < 6; ++i)
		if (recent.GetItemText(i) != root.string())
			paths.push_back(recent.GetItemText(i));
	recent.ClearItems();
	for (size_t i = 0; i < paths.size(); ++i)
	{
		section.Set(("folder"+std::to_string(i)).c_str(), paths[i].c_str());
		recent.AddItem(paths[i]);
	}
	recent.SetSelectedWithoutCallback(-1);
	project.SetVisible(false);
	directory.SetValue(root.string());
	if (!enabled) SetLayout(true);
	assetsOpen = true;
	search.SetValue("");
	kinds.SetSelectedWithoutCallback(0);
	Scan();
}

void ArtistWorkspace::Scan()
{
	items.clear();
	thumbnails.clear();
	pendingPreview.clear();
	std::map<std::string, uint64_t> dirs;
	std::error_code ec;
	auto opts = fs::directory_options::skip_permission_denied;
	for (fs::recursive_directory_iterator it(root,opts,ec), end; !ec && it != end; it.increment(ec))
	{
		const auto& path = it->path();
		auto name = path.filename().string();
		if (name.empty() || name.front()=='.' || name=="build" || name=="node_modules" || it->is_symlink(ec))
		{
			it.disable_recursion_pending();
			continue;
		}
		if (!it->is_regular_file(ec))
			continue;
		auto ext = wi::helper::toUpper(path.extension().string());
		Kind kind;
		if (ext==".WISCENE")
			kind = path.stem().extension()==".prefab" ? Prefab : SceneFile;
		else if (ext==".GLB" || ext==".GLTF" || ext==".OBJ" || ext==".FBX" || ext==".PLY" || ext==".VRM")
			kind = Model;
		else if (ext==".PNG" || ext==".JPG" || ext==".JPEG" || ext==".DDS" || ext==".TGA" || ext==".HDR" || ext==".BMP")
			kind = Texture;
		else
			continue;
		auto folder = dirs.try_emplace(path.parent_path().lexically_relative(root).string(), dirs.size()+1);
		items.push_back({path, kind, wi::helper::toUpper(name), folder.first->second});
	}
	std::sort(items.begin(),items.end(),[](const Item& a,const Item& b) { return a.path < b.path; });
	folders.ClearItems();
	folders.AddItem("All folders");
	for (const auto& [dir,id] : dirs)
		folders.AddItem(dir,id);
	folders.SetSelectedWithoutCallback(0);
	choose.SetTooltip(root.string());
	Filter();
}

void ArtistWorkspace::Filter()
{
	drag = -1;
	first = 0;
	redraw = true;
	matches.clear();
	const auto folder = folders.GetSelectedUserdata();
	const auto query = wi::helper::toUpper(search.GetCurrentInputValue());
	for (int i = 0; i < int(items.size()); ++i)
	{
		const auto& item = items[i];
		if (kinds.GetSelected()>0 && item.kind != kinds.GetSelected())
			continue;
		if (folder && item.folder != folder)
			continue;
		if (item.searchName.find(query)!=std::string::npos)
			matches.push_back(i);
	}
}

void ArtistWorkspace::LayoutBrowser(float width)
{
	auto place = [](Widget& widget,float x,float y,float w,float h) {
		widget.SetPos({x,y});
		widget.SetSize({w,h});
	};
	float h = bottom;
	place(search,75,8,std::min(250.f,width-425),24);
	float x = search.GetSize().x + 85;
	place(kinds,x,8,92,24);
	place(folders,x+125,8,std::max(60.f,width-x-295),24);
	place(prev,width-134,8,26,24);
	place(page,width-104,8,56,24);
	place(next,width-45,8,26,24);
	place(status,8,h-37,width-158,23);
	place(prefab,width-143,h-37,126,23);
	prefab.SetEnabled(!e.translator.selected.empty());
	int count = std::clamp(int((width-20)/119), 3, 12);
	if (count!=columns)
	{
		columns=count;
		first=0;
		redraw=true;
	}
	if (first>=int(matches.size()))
		first=0;
	float tileWidth = (width-20)/columns;
	prev.SetEnabled(first>0);
	next.SetEnabled(first+columns<int(matches.size()));
	page.SetText(std::to_string(first/columns+1)+"/"+std::to_string(std::max(1,(int(matches.size())+columns-1)/columns)));
	if (drag<0)
	{
		status.SetText(root.filename().string()+"  /  "+std::to_string(matches.size())+" assets    Drag to place or assign");
		status.SetTooltip(root.string());
	}
	for (int i=0;i<12;++i)
	{
		auto& t = tiles[i];
		bool show=i<columns && first+i<int(matches.size());
		t.button.SetVisible(show);
		t.label.SetVisible(show);
		if (!show)
		{
			if (t.index>=0)
				t.button.SetImage({});
			t.index=-1;
			continue;
		}
		place(t.button,7+i*tileWidth,41,tileWidth-6,h-109);
		place(t.label,7+i*tileWidth,h-66,tileWidth-6,22);
		if (!redraw)
			continue;
		t.index=matches[first+i];
		auto& item=items[t.index];
		t.button.SetImage({});
		t.button.SetColor(wi::Color(35,49,67,255),IDLE);
		t.button.SetText(item.kind==Model?ICON_MESH:item.kind==Texture?ICON_MATERIAL:ICON_OBJECT);
		t.button.SetTooltip(item.path.string()+(item.kind==Texture?"\nDrag to a surface slot. Click to create a sprite.":
			item.kind==SceneFile?"\nClick to open a tab or drag to merge.":"\nClick to import or drag into the viewport."));
		t.label.SetText(item.path.filename().string());
	}
	redraw=false;
	UpdatePreview();
}

void ArtistWorkspace::UpdatePreview()
{
	// At most one new preview per frame, no background imports during Play.
	if (e.session || !wi::initializer::IsInitializeFinished() || wi::jobsystem::IsBusy(e.loadmodel_workload))
		return;
	if (wi::jobsystem::IsBusy(previewJob))
		return;
	bool loaded=false;
	if (!pendingPreview.empty())
	{
		// A refresh clears the pending key. Never publish into a different scan.
		auto it = thumbnails.find(pendingPreview);
		if (it != thumbnails.end() && !previewPixels.empty())
		{
			wi::graphics::Texture texture;
			if (wi::texturehelper::CreateTexture(texture, previewPixels.data(), PreviewSize, PreviewSize))
				it->second.SetTexture(texture);
			loaded=true;
		}
		pendingPreview.clear();
	}
	for (auto& t : tiles)
	{
		if (t.index<0 || t.button.sprites[IDLE].textureResource.IsValid())
			continue;
		auto& item=items[t.index];
		auto it=thumbnails.find(item.path);
		if (it==thumbnails.end())
		{
			if (loaded)
				continue;
			loaded=true;
			if (thumbnails.size()>=24)
			{
				// Keep visible tiles in the cache, including failed decodes.
				auto victim = thumbnails.begin();
				while (std::any_of(std::begin(tiles), std::end(tiles), [&](const Tile& tile) {
					return tile.index >= 0 && items[tile.index].path == victim->first;
				}))
					++victim;
				thumbnails.erase(victim);
			}
			it=thumbnails.try_emplace(item.path).first;
			auto& resource=it->second;
			std::string path=item.path.string();
			std::error_code ec;
			if (!fs::is_regular_file(item.path,ec))
				continue;
			if (item.kind==SceneFile || item.kind==Prefab)
			{
				auto image=wi::Archive::PeekThumbnail(path);
				if (image.IsValid())
					resource.SetTexture(image);
			}
			else if (item.kind==Texture && wi::helper::toUpper(item.path.extension().string())==".DDS")
			{
				auto image=wi::resourcemanager::Load(path, wi::resourcemanager::Flags::STREAMING);
				if (image.IsValid() && image.GetTexture().IsValid() && image.GetTexture().desc.array_size==1)
					resource = image;
			}
			else
			{
				auto source = item.path;
				if (item.kind==Model)
					source.replace_extension(".png");
				if (item.kind==Model && !fs::is_regular_file(source,ec))
				{
					if (fs::file_size(item.path,ec)<8*1024*1024)
						resource=ModelThumbnail(path);
				}
				else
				{
					pendingPreview = item.path;
					wi::jobsystem::Execute(previewJob, [this, file=source.string()](wi::jobsystem::JobArgs) {
						previewPixels = DecodePreview(file);
					});
				}
			}
		}
		if (it->second.IsValid())
		{
			t.button.SetImage(it->second);
			t.button.SetText("");
			t.button.SetColor(wi::Color::White(), IDLE);
		}
	}
}

void ArtistWorkspace::UseAsset(int index)
{
	const auto item=items[index];
	wi::eventhandler::Subscribe_Once(wi::eventhandler::EVENT_THREAD_SAFE_POINT,[this,item](uint64_t) {
		if (e.session || dragTab!=e.GetCurrentEditorScene().id)
			return;
		if (item.kind==SceneFile)
			e.NewScene();
		e.Open(item.path.string(),nullptr,item.kind==Prefab);
	});
}

static bool Placement(EditorComponent& e, XMFLOAT3& position)
{
	auto p=wi::input::GetPointer();
	if (!e.viewport3D_hitbox.intersects({p.x,p.y}))
		return false;
	auto ray=wi::renderer::GetPickRay(long(p.x-e.viewport3D_hitbox.pos.x),long(p.y-e.viewport3D_hitbox.pos.y),
		*e.renderPath,e.GetCurrentEditorScene().camera);
	auto hit=wi::scene::Pick(ray,wi::enums::FILTER_OBJECT_ALL,~0u,e.GetCurrentScene());
	if (hit.entity!=INVALID_ENTITY)
		position=hit.position;
	else
	{
		float distance=std::abs(ray.direction.y)>0.001f ? -ray.origin.y/ray.direction.y : -1;
		if (distance<=0 || distance>1000)
			distance=5;
		XMStoreFloat3(&position,XMLoadFloat3(&ray.origin)+XMLoadFloat3(&ray.direction)*distance);
	}
	if (e.translator.gridSnap || wi::input::Down(wi::input::KEYBOARD_BUTTON_LCONTROL))
	{
		float spacing=std::max(0.001f,e.translator.translate_snap);
		position.x=std::round(position.x/spacing)*spacing;
		position.z=std::round(position.z/spacing)*spacing;
	}
	return true;
}

void ArtistWorkspace::Drag()
{
	if (drag<0)
		return;
	auto p=wi::input::GetPointer();
	if (wi::input::Down(wi::input::KEYBOARD_BUTTON_ESCAPE) || dragTab!=e.GetCurrentEditorScene().id)
	{
		CancelDrag();
		return;
	}
	if (std::abs(start.x-p.x)+std::abs(start.y-p.y)>5)
		dragMoved=true;
	if (!dragMoved)
		return;
	status.SetText(items[drag].path.filename().string()+"   /   Esc to cancel");
	XMFLOAT3 position;
	if (items[drag].kind!=Texture && Placement(e,position))
		wi::renderer::DrawBox(XMMatrixScaling(0.25f,0.25f,0.25f) *
			XMMatrixTranslation(position.x,position.y+0.25f,position.z),{0.2f,1,0.75f,1},false);
}

void ArtistWorkspace::Release()
{
	if (drag<0)
		return;
	const auto item=items[drag];
	drag=-1;
	if (!dragMoved || dragTab!=e.GetCurrentEditorScene().id || wi::input::Down(wi::input::KEYBOARD_BUTTON_ESCAPE))
		return;
	if (item.kind==Texture)
	{
		auto p=wi::input::GetPointer();
		if (surface.IsVisible() && !surface.IsCollapsed() && e.componentsWnd.IsVisible())
			for (int i=0;i<4;++i)
				if (slots[i].hitBox.intersects({p.x,p.y}))
					AssignTexture(i,item.path.string());
		return;
	}
	XMFLOAT3 position;
	if (Placement(e,position))
		e.Open(item.path.string(),&position,true);
}
