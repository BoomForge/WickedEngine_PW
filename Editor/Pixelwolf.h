#pragma once
#include "wiScene.h"
#include <map>
#include <variant>

namespace pixelwolf
{
	using wi::scene::Scene;
	using wi::scene::CameraComponent;
	using wi::ecs::Entity;
	using Value = std::variant<bool, float, std::string, Entity>;

	struct Property
	{
		const char* name;
		Value initial;
		float minimum = -FLT_MAX;
		float maximum = FLT_MAX;
	};

	struct Settings
	{
		std::map<std::string, Value> values;
		void Serialize(wi::Archive&, wi::ecs::EntitySerializer&);
		Value Read(const Property&) const;
	};

	struct Behaviour
	{
		virtual ~Behaviour() = default;
		virtual void Update(Scene&, CameraComponent&, float dt) = 0;
	};
	struct Type
	{
		const char* key;
		const char* title;
		std::vector<Property> properties;
		std::unique_ptr<Behaviour> (*start)(Scene&, Entity, const Settings&);
		wi::ecs::ComponentManager<Settings>& Components(Scene&) const;
		void Add(Scene&, Entity) const;
	};
	const Type& FirstPerson();
	const std::vector<const Type*>& Types();
	void Register(Scene&);
	bool HasGameplay(Scene&);

	struct Session
	{
		Scene scene;
		CameraComponent camera;
		std::vector<std::unique_ptr<Behaviour>> behaviours;
		void Start(Scene&, const CameraComponent&);
		void Update(float dt);
	};

	Entity CreateRoom(Scene&);
}
