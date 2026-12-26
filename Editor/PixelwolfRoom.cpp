#include "stdafx.h"
#include "Pixelwolf.h"

namespace pixelwolf
{
	Entity CreateRoom(Scene& scene)
	{
		auto box = [&](const char* name, XMFLOAT3 position, XMFLOAT3 halfSize, XMFLOAT4 color) {
			auto id = scene.Entity_CreateCube(name);
			auto& transform = *scene.transforms.GetComponent(id);
			transform.Scale(halfSize);
			transform.Translate(position);
			scene.objects.GetComponent(id)->filterMask |= wi::enums::FILTER_NAVIGATION_MESH;
			scene.materials.GetComponent(id)->SetBaseColor(color);
		};
		const XMFLOAT4 wall(0.4f, 0.52f, 0.6f, 1);
		box("Floor", {0,-0.25f,0}, {6,0.25f,6}, {0.25f,0.27f,0.3f,1});
		box("North", {0,1.5f,6}, {6,1.5f,0.2f}, wall);
		box("South", {0,1.5f,-6}, {6,1.5f,0.2f}, wall);
		box("East", {6,1.5f,0}, {0.2f,1.5f,6}, wall);
		box("West", {-6,1.5f,0}, {0.2f,1.5f,6}, wall);
		box("Barrier", {0,0.7f,1}, {1,0.7f,0.5f}, {0.85f,0.28f,0.08f,1});
		box("Pillar", {-3,1.5f,-1}, {0.5f,1.5f,0.5f}, {0.1f,0.5f,0.42f,1});
		scene.Entity_CreateLight("Room light", {0,3,-1}, {1,0.94f,0.82f}, 45, 15);
		auto spawn = scene.Entity_CreateTransform("Player spawn");
		scene.transforms.GetComponent(spawn)->Translate(XMFLOAT3(0,0.6f,-4));
		FirstPerson().Add(scene, spawn);
		return spawn;
	}
}
