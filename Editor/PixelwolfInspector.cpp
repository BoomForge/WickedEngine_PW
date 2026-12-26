#include "stdafx.h"
#include "PixelwolfInspector.h"

namespace pixelwolf
{
	using namespace wi::gui;

	void Inspector::Edit(const Property* property, Value value)
	{
		auto& components = type->Components(editor->GetCurrentScene());
		auto settings = components.GetComponent(entity);
		if (!settings)
			return;
		auto& archive = editor->AdvanceHistory();
		archive << EditorComponent::HISTORYOP_COMPONENT_DATA;
		editor->RecordEntity(archive, entity);
		if (property)
		{
			settings->values[property->name] = value;
			settings->values[property->name] = settings->Read(*property);
		}
		else
			components.Remove(entity);
		editor->RecordEntity(archive, entity);
		editor->componentsWnd.RefreshEntityTree();
	}

	void Inspector::Create(EditorComponent* owner, const Type* definition)
	{
		editor = owner;
		type = definition;
		Window::Create(type->title, WindowControls::COLLAPSE | WindowControls::CLOSE | WindowControls::FIT_ALL_WIDGETS_VERTICAL);
		SetSize(XMFLOAT2(320, 36 + 26 * float(type->properties.size())));
		closeButton.SetTooltip("Remove gameplay component");
		OnClose([this](EventArgs) { Edit(nullptr, false); });
		for (auto& property : type->properties)
		{
			auto p = &property;
			if (std::holds_alternative<bool>(p->initial))
			{
				auto field = std::make_unique<CheckBox>();
				field->Create(std::string(p->name) + "  ");
				field->OnClick([this,p](EventArgs a) { Edit(p, a.bValue); });
				fields.push_back(std::move(field));
			}
			else if (std::holds_alternative<Entity>(p->initial))
			{
				auto field = std::make_unique<ComboBox>();
				field->Create(std::string(p->name) + "  ");
				field->OnSelect([this,p](EventArgs a) { Edit(p, Entity(a.userdata)); });
				fields.push_back(std::move(field));
			}
			else
			{
				auto field = std::make_unique<TextInputField>();
				field->Create("");
				field->SetDescription(std::string(p->name) + "  ");
				field->OnInputAccepted([this,p](EventArgs a) {
					if (std::holds_alternative<float>(p->initial))
					{
						char* end = nullptr;
						float number = std::strtof(a.sValue.c_str(), &end);
						if (end != a.sValue.c_str() && !*end && std::isfinite(number))
							Edit(p, number);
					}
					else
						Edit(p, a.sValue);
				});
				fields.push_back(std::move(field));
			}
			AddWidget(fields.back().get());
		}
		SetVisible(false);
	}

	void Inspector::Bind(Entity id)
	{
		auto& scene = editor->GetCurrentScene();
		auto settings = type->Components(scene).GetComponent(id);
		if (IsVisible() != (settings != nullptr))
			SetVisible(settings != nullptr);
		entity = id;
		if (!settings)
			return;
		for (size_t i = 0; i < fields.size(); ++i)
		{
			auto& field = *fields[i];
			auto value = settings->Read(type->properties[i]);
			if (auto check = std::get_if<bool>(&value))
				static_cast<CheckBox&>(field).SetCheck(*check);
			else if (auto target = std::get_if<Entity>(&value))
			{
				auto& combo = static_cast<ComboBox&>(field);
				if (combo.GetState() != IDLE)
					continue;
				wi::unordered_set<Entity> ids;
				scene.FindAllEntities(ids);
				combo.ClearItems();
				combo.AddItem("None", wi::ecs::INVALID_ENTITY);
				for (auto candidate : ids)
				{
					auto name = scene.names.GetComponent(candidate);
					combo.AddItem((name ? name->name : "Entity") + " #" + std::to_string(candidate), candidate);
				}
				combo.SetSelectedByUserdataWithoutCallback(ids.count(*target) ? *target : wi::ecs::INVALID_ENTITY);
			}
			else if (field.GetState() != ACTIVE)
			{
				auto& input = static_cast<TextInputField&>(field);
				if (auto number = std::get_if<float>(&value))
					input.SetValue(*number);
				else
					input.SetValue(std::get<std::string>(value));
			}
		}
	}

	void Inspector::ResizeLayout()
	{
		Window::ResizeLayout();
		float y = 4;
		for (size_t i = 0; i < fields.size(); ++i)
		{
			fields[i]->SetPos(XMFLOAT2(128, y));
			fields[i]->SetSize(XMFLOAT2(std::holds_alternative<bool>(type->properties[i].initial) ?
				20.f : std::max(40.f, GetSize().x - 145), 20));
			y += 26;
		}
	}
}
