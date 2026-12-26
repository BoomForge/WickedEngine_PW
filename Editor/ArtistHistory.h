#pragma once
#include "Editor.h"

namespace pixelwolf
{
	// Each slider owns its gesture state. The archive stores entity IDs and scalar
	// values only, so changing a light never rebuilds its mesh or its children.
	struct SliderGesture
	{
		using Entity = wi::ecs::Entity;
		using Setter = EditorComponent::EditorScene::HistoryEntry::Setter;
		uint64_t tabID = 0;
		int position = -1;
		size_t afterOffset = 0;
		wi::vector<Entity> targets;

		void Apply(EditorComponent& editor, Setter setter, float value,
			const wi::vector<Entity>& ids, const wi::vector<float>& before)
		{
			// A new press can land on exactly the old value before moving.
			if (wi::input::Press(wi::input::MOUSE_BUTTON_LEFT) || wi::input::IsTouchPanStarting())
				position = -1;
			if (ids.empty() || !std::isfinite(value) ||
				std::all_of(before.begin(), before.end(), [value](float old) { return old == value; }))
				return;

			auto& tab = editor.GetCurrentEditorScene();
			const bool continuing = (wi::input::Down(wi::input::MOUSE_BUTTON_LEFT) || wi::input::IsTouchPanning())
				&& tab.id == tabID && position >= 0 && position == tab.historyPos
				&& tab.has_unsaved_changes && ids == targets
				&& tab.history[position].setValue == setter && !tab.history[position].IsReadMode();
			if (!continuing)
			{
				auto& archive = editor.AdvanceHistory();
				tabID = tab.id;
				position = tab.historyPos;
				targets = ids;
				tab.history[position].setValue = setter;
				archive << EditorComponent::HISTORYOP_SLIDER << ids << before;
				afterOffset = archive.GetPos();
			}
			auto& entry = tab.history[position];
			entry.Jump(afterOffset);
			entry << value;
			for (Entity id : ids)
				setter(tab.scene, id, value);
		}
	};

	template<typename Resolve, typename Find>
	auto MakeSliderBinder(EditorComponent& editor, Resolve resolve, Find find)
	{
		using Entity = wi::ecs::Entity;
		using Scene = wi::scene::Scene;
		// The history setter must not retain a component pointer or a window.
		static_assert(std::is_empty_v<Find>);
		static const auto lookup = find;
		return [&editor, resolve](wi::gui::Slider& slider, auto read, auto write) {
			static_assert(std::is_empty_v<decltype(write)>);
			static const auto apply = write;
			slider.OnSlide([&editor, resolve, read, gesture = SliderGesture{}](const wi::gui::EventArgs& args) mutable {
				auto& scene = editor.GetCurrentScene();
				wi::vector<Entity> ids;
				wi::vector<float> before;
				wi::unordered_set<Entity> seen;
				for (const auto& pick : editor.translator.selected)
				{
					Entity id = resolve(scene, pick);
					auto component = lookup(scene, id);
					if (component && seen.insert(id).second)
					{
						ids.push_back(id);
						before.push_back(read(*component));
					}
				}
				gesture.Apply(editor, [](Scene& scene, Entity id, float value) {
					if (auto component = lookup(scene, id))
						apply(component, value);
				}, args.fValue, ids, before);
			});
		};
	}
}
