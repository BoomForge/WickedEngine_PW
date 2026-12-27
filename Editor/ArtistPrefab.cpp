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
	ids = selected;
	std::unordered_set<Entity> meshes, materials, armatures, bones, data;
	for (Entity id : selected)
	{
		if (auto* object = source.objects.GetComponent(id))
		{
			if (object->meshID != INVALID_ENTITY)
				meshes.insert(object->meshID);
		}
		if (source.meshes.Contains(id))
			meshes.insert(id);
		if (source.armatures.Contains(id))
			armatures.insert(id);
		if (auto* animation = source.animations.GetComponent(id))
		{
			for (const auto& sampler : animation->samplers)
			{
				if (sampler.data == INVALID_ENTITY)
					continue;
				if ((sampler.scene && sampler.scene != &source) || !source.animation_datas.Contains(sampler.data))
				{
					e.PostSaveText("Cannot save prefab with missing or external animation data.");
					return;
				}
				data.insert(sampler.data);
			}
		}
	}
	for (Entity id : meshes)
	{
		auto* mesh = source.meshes.GetComponent(id);
		if (!mesh)
		{
			e.PostSaveText("Cannot save prefab with a missing mesh.");
			return;
		}
		if (mesh->IsSkinned())
			armatures.insert(mesh->armatureID);
		for (const auto& part : mesh->subsets)
		{
			if (part.materialID == INVALID_ENTITY)
				continue;
			if (!source.materials.Contains(part.materialID))
			{
				e.PostSaveText("Cannot save prefab with a missing material.");
				return;
			}
			materials.insert(part.materialID);
		}
	}
	// Preserve the transform paths from bones to the selected hierarchy,
	// without pulling in unrelated siblings or objects on resource entities.
	auto includePath = [&](Entity id) {
		while (id != INVALID_ENTITY && !selected.count(id) && bones.insert(id).second)
		{
			auto* parent = source.hierarchy.GetComponent(id);
			id = parent ? parent->parentID : INVALID_ENTITY;
		}
	};
	for (Entity id : armatures)
	{
		auto* rig = source.armatures.GetComponent(id);
		if (!rig || rig->boneCollection.size() != rig->inverseBindMatrices.size())
		{
			e.PostSaveText("Cannot save prefab with an incomplete armature.");
			return;
		}
		includePath(id);
		for (Entity bone : rig->boneCollection)
		{
			if (!source.transforms.Contains(bone))
			{
				e.PostSaveText("Cannot save prefab with a missing bone.");
				return;
			}
			includePath(bone);
		}
	}
	for (const auto* group : {&meshes, &materials, &armatures, &bones, &data})
		ids.insert(group->begin(), group->end());

	auto external = [&](Entity id) { return id != INVALID_ENTITY && !ids.count(id); };
	for (Entity id : selected)
	{
		if (auto* animation = source.animations.GetComponent(id))
		{
			for (const auto& channel : animation->channels)
				if (external(channel.target))
				{
					e.PostSaveText("Include all animation targets in the prefab selection.");
					return;
				}
			for (const auto& retarget : animation->retargets)
				if (external(retarget.source))
				{
					e.PostSaveText("Include the animation retarget source in the prefab selection.");
					return;
				}
		}
		if (auto* ik = source.inverse_kinematics.GetComponent(id); ik && external(ik->target))
		{
			e.PostSaveText("Include the IK target in the prefab selection.");
			return;
		}
		for (auto* type : pixelwolf::Types())
		{
			if (auto* settings = type->Components(source).GetComponent(id))
				for (const auto& property : settings->values)
					if (auto* link = std::get_if<Entity>(&property.second); link && external(*link))
					{
						e.PostSaveText("Include the linked gameplay entity in the prefab selection.");
						return;
					}
		}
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
			for (auto& entry:prefabScene.componentLibrary.entries)
			{
				auto manager=entry.second.component_manager.get();
				if (manager == &prefabScene.names ||
					(manager == &prefabScene.meshes && meshes.count(id)) ||
					(manager == &prefabScene.materials && materials.count(id)) ||
					(manager == &prefabScene.armatures && armatures.count(id)) ||
					(manager == &prefabScene.animation_datas && data.count(id)) ||
					((manager == &prefabScene.transforms || manager == &prefabScene.hierarchy) && bones.count(id)))
					continue;
				manager->Remove(id);
			}
			continue;
		}
		auto parent=source.hierarchy.GetComponent(id);
		if (parent && !selected.count(parent->parentID) && !bones.count(parent->parentID))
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
	// A single placement root keeps the rig and objects together. Ignore
	// automatically included rig roots when choosing the artist's pivot.
	wi::vector<Entity> roots;
	XMVECTOR center = XMVectorZero();
	size_t count = 0;
	for (Entity id : prefabScene.transforms.GetEntityArray())
	{
		if (prefabScene.hierarchy.Contains(id))
			continue;
		roots.push_back(id);
		if (selected.count(id))
		{
			center += XMLoadFloat3(&prefabScene.transforms.GetComponent(id)->translation_local);
			++count;
		}
	}
	if (roots.size() > 1 && count > 0)
	{
		const Entity group = prefabScene.Entity_CreateTransform(base);
		auto* pivot = prefabScene.transforms.GetComponent(group);
		pivot->Translate(center / float(count));
		pivot->UpdateTransform();
		for (Entity id : roots)
			prefabScene.Component_Attach(id, group);
	}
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
