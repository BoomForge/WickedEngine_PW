#pragma once
#include "Editor.h"

namespace pixelwolf
{
	// SetSubsetMaterial applies to the corresponding subset in every LOD.
	// Retain only those bindings, so replay never replaces a mesh hierarchy.
	inline void AssignSubset(EditorComponent& editor, wi::ecs::Entity id, uint32_t subset, wi::ecs::Entity target)
	{
		auto* mesh = editor.GetCurrentScene().meshes.GetComponent(id);
		if (!mesh)
			return;

		std::vector<std::pair<uint32_t, wi::ecs::Entity>> changes;
		for (uint32_t lod = 0; lod < mesh->GetLODCount(); ++lod)
		{
			uint32_t first, last;
			mesh->GetLODSubsetRange(lod, first, last);
			if (subset >= last - first)
				continue;
			const auto original = mesh->subsets[first + subset].materialID;
			if (original != target)
				changes.emplace_back(first + subset, original);
		}
		if (changes.empty())
			return;
		editor.AdvanceHistory() << EditorComponent::HISTORYOP_WORLD;
		editor.GetCurrentEditorScene().history.back().restoreWorld =
			[id, target, changes = std::move(changes)](wi::scene::Scene& scene, bool undo) {
				if (auto* mesh = scene.meshes.GetComponent(id))
					for (const auto& [index, original] : changes)
						if (index < mesh->subsets.size())
							mesh->subsets[index].materialID = undo ? original : target;
			};
		mesh->SetSubsetMaterial(subset, target);
	}
}
