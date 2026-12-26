#include "stdafx.h"
#include "Pixelwolf.h"

namespace pixelwolf
{
	using namespace wi::ecs;

	const std::vector<const Type*>& Types()
	{
		static const std::vector<const Type*> types = { &FirstPerson() };
		return types;
	}

	void Register(Scene& scene)
	{
		for (auto type : Types())
			if (!scene.componentLibrary.Get<Settings>(type->key))
				scene.componentLibrary.Register<Settings>(type->key, 1);
	}

	ComponentManager<Settings>& Type::Components(Scene& scene) const
	{
		return *scene.componentLibrary.Get<Settings>(key);
	}

	void Type::Add(Scene& scene, Entity entity) const
	{
		auto& components = Components(scene);
		if (components.Contains(entity))
			return;
		auto& settings = components.Create(entity);
		for (auto& property : properties)
			settings.values[property.name] = property.initial;
	}

	Value Settings::Read(const Property& p) const
	{
		auto it = values.find(p.name);
		if (it == values.end() || it->second.index() != p.initial.index())
			return p.initial;
		if (auto number = std::get_if<float>(&it->second))
			return std::isfinite(*number) ? Value(std::clamp(*number, p.minimum, p.maximum)) : p.initial;
		return it->second;
	}

	// v1 tags follow Value order. SerializeEntity remaps links on load and duplication.
	void Settings::Serialize(wi::Archive& archive, EntitySerializer& seri)
	{
		if (archive.IsReadMode())
		{
			values.clear();
			uint32_t count;
			archive >> count;
			for (uint32_t i = 0; i < count; ++i)
			{
				std::string name;
				uint32_t tag;
				archive >> name >> tag;
				auto& value = values[name];
				switch (tag)
				{
				case 0: archive >> value.emplace<bool>(); break;
				case 1: archive >> value.emplace<float>(); break;
				case 2: archive >> value.emplace<std::string>(); break;
				case 3: SerializeEntity(archive, value.emplace<Entity>(), seri); break;
				default: wilog_error("Invalid Pixelwolf property tag"); return;
				}
			}
			return;
		}
		archive << uint32_t(values.size());
		for (auto& [name, value] : values)
		{
			archive << name << uint32_t(value.index());
			std::visit([&](auto& item) {
				if constexpr (std::is_same_v<std::decay_t<decltype(item)>, Entity>)
					SerializeEntity(archive, item, seri);
				else
					archive << item;
			}, value);
		}
	}

	bool HasGameplay(Scene& scene)
	{
		for (auto type : Types())
			if (type->Components(scene).GetCount())
				return true;
		return false;
	}

	void Session::Start(Scene& source, const CameraComponent& view)
	{
		Register(scene);
		camera = view;
		// Same in-memory component copy as Wicked prefab instantiation.
		// No embedded resource payload, and the authoring scene stays alive.
		{
			wi::Archive archive;
			EntitySerializer seri;
			source.componentLibrary.Serialize(archive, seri);
			archive.SetReadModeAndResetPos(true);
			scene.componentLibrary.Serialize(archive, seri);
		}
		// Do not launch duplicate Lua processes in the global interpreter.
		scene.scripts.Clear();
		scene.Update(0);
		for (auto type : Types())
		{
			auto& components = type->Components(scene);
			for (size_t i = 0; i < components.GetCount(); ++i)
				if (auto instance = type->start(scene, components.GetEntity(i), components[i]))
					behaviours.push_back(std::move(instance));
		}
	}

	void Session::Update(float dt)
	{
		for (auto& behaviour : behaviours)
			behaviour->Update(scene, camera, dt);
	}
}
