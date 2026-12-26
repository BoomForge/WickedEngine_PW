#pragma once
#include "Pixelwolf.h"
#include "wiGUI.h"

class EditorComponent;

namespace pixelwolf
{
	class Inspector final : public wi::gui::Window
	{
		EditorComponent* editor = nullptr;
		const Type* type = nullptr;
		Entity entity = wi::ecs::INVALID_ENTITY;
		std::vector<std::unique_ptr<wi::gui::Widget>> fields;
		void Edit(const Property* property, Value value);
	public:
		void Create(EditorComponent*, const Type*);
		void Bind(Entity);
		void ResizeLayout() override;
	};
}
