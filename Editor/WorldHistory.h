#pragma once
#include "Editor.h"

namespace pixelwolf
{
	// The history entry owns both snapshots. A control may update the final
	// snapshot only while its original entry is still at the top of this tab.
	template<typename State>
	struct WorldGesture
	{
		using Apply = void (*)(wi::scene::Scene&, const State&);
		std::weak_ptr<State> pending;
		uint64_t tabID = 0;
		int position = -1;

		void BeginSample()
		{
			if (wi::input::Press(wi::input::MOUSE_BUTTON_LEFT) || wi::input::IsTouchPanStarting())
				pending.reset();
		}

		void Commit(EditorComponent& editor, State before, State after, Apply apply)
		{
			auto& tab = editor.GetCurrentEditorScene();
			auto last = pending.lock();
			if (last && tab.id == tabID && position == tab.historyPos && tab.has_unsaved_changes &&
				!tab.history[position].IsReadMode() && last->SameTargets(after) &&
				(wi::input::Down(wi::input::MOUSE_BUTTON_LEFT) || wi::input::IsTouchPanning()))
			{
				*last = std::move(after);
				return;
			}
			editor.AdvanceHistory() << EditorComponent::HISTORYOP_WORLD;
			tabID = tab.id;
			position = tab.historyPos;
			last = std::make_shared<State>(std::move(after));
			pending = last;
			tab.history[position].restoreWorld = [before = std::move(before), last, apply](wi::scene::Scene& scene, bool undo) {
				apply(scene, undo ? before : *last);
			};
		}
	};
}
