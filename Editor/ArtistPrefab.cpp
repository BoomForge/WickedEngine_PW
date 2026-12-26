#include "stdafx.h"
#include "ArtistWorkspace.h"
#include "PixelwolfFiles.h"
#include <unordered_set>

using namespace wi::scene;
using namespace wi::ecs;

void ArtistWorkspace::SavePrefab()
{
	auto& source=e.GetCurrentScene();
	if (e.translator.selected.empty())
		return;
	if (e.main->config.GetSection("artist").GetText("root").empty())
	{
		project.SetVisible(true);
		e.PostSaveText("Choose a project folder before saving prefabs.");
		return;
	}
	std::unordered_set<Entity> selected, ids;
	for (const auto& pick:e.translator.selected)
	{
		selected.insert(pick.entity);
		source.ForEachChild(pick.entity,[&](Entity id){selected.insert(id);});
	}
	ids=selected;
	for (Entity id:selected)
	{
		auto obj=source.objects.GetComponent(id);
		if (!obj)
			continue;
		auto mesh=source.meshes.GetComponent(obj->meshID);
		if (!mesh)
			continue;
		ids.insert(obj->meshID);
		for (auto& part:mesh->subsets)
			if (source.materials.Contains(part.materialID))
				ids.insert(part.materialID);
	}

	// One serializer across the selection keeps internal references intact.
	Scene prefabScene;
	pixelwolf::Register(prefabScene);
	{
		wi::Archive copy;
		EntitySerializer seri;
		seri.allow_remap=false;
		for (Entity id:ids)
			source.Entity_Serialize(copy,seri,id,Scene::EntitySerializeFlags::NONE);
		copy.SetReadModeAndResetPos(true);
		for (size_t i=0;i<ids.size();++i)
			prefabScene.Entity_Serialize(copy,seri,INVALID_ENTITY,Scene::EntitySerializeFlags::NONE);
	}
	for (Entity id:ids)
	{
		if (!selected.count(id))
		{
			// An external mesh can live on another object. Include only its resources.
			for (auto& entry:prefabScene.componentLibrary.entries)
			{
				auto manager=entry.second.component_manager.get();
				if (manager!=&prefabScene.names && manager!=&prefabScene.materials && manager!=&prefabScene.meshes)
					manager->Remove(id);
			}
			continue;
		}
		auto parent=source.hierarchy.GetComponent(id);
		if (parent && !selected.count(parent->parentID))
		{
			prefabScene.hierarchy.Remove(id);
			auto transform=prefabScene.transforms.GetComponent(id);
			if (transform)
			{
				transform->ClearTransform();
				transform->MatrixTransform(source.ComputeEntityMatrixRecursive(id));
			}
		}
	}
	std::error_code ec;
	auto folder=root/"Assets"/"Prefabs";
	std::filesystem::create_directories(folder,ec);
	if (ec)
	{
		e.PostSaveText("Cannot create prefab folder.");
		return;
	}
	auto name=source.names.GetComponent(e.translator.selected.front().entity);
	std::string base=name && !name->name.empty()?name->name:"Selection";
	for (char& c:base)
		if (c=='/' || c=='\\' || c=='.' || c==':') c='_';
	auto file=folder/(base+".prefab.wiscene");
	for (int i=2;std::filesystem::exists(file,ec) && !ec;++i)
		file=folder/(base+" "+std::to_string(i)+".prefab.wiscene");
	if (ec)
		return;
	wi::Archive archive(file.string(),false);
	prefabScene.Serialize(archive);
	if (!pixelwolf::SaveSceneArchive(archive,file.string()))
	{
		e.PostSaveText("Could not save prefab.");
		return;
	}
	e.PostSaveText("Saved prefab: ",file.filename().string());
	search.SetValue("");
	kinds.SetSelectedWithoutCallback(Prefab);
	Scan();
}
