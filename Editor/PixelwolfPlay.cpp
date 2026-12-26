#include "stdafx.h"
#include "Pixelwolf.h"

void EditorComponent::CreateTestRoom()
{
	ClearSelected();
	AddSelected(pixelwolf::CreateRoom(GetCurrentScene()));
	auto& tab = GetCurrentEditorScene();
	tab.has_unsaved_changes = true;
	tab.camera_transform.ClearTransform();
	tab.camera_transform.RotateRollPitchYaw(XMFLOAT3(0.85f, 0, 0));
	tab.camera_transform.Translate(XMFLOAT3(0, 11, -9));
	tab.camera_transform.UpdateTransform();
	tab.camera.TransformCamera(tab.camera_transform);
	tab.camera.UpdateCamera();
	componentsWnd.RefreshEntityTree();
	RefreshSceneList();
}

void EditorComponent::BeginPlay()
{
	playRequested = false;
	if (session || wi::jobsystem::IsBusy(loadmodel_workload))
		return;
	paintToolWnd.FinishStroke();
	StopInteractions();
	session = std::make_unique<pixelwolf::Session>();
	session->Start(GetCurrentScene(), GetCurrentEditorScene().camera);
	if (session->behaviours.empty())
	{
		session.reset();
		PostSaveText("No active gameplay component. Check Enabled and Transform.");
		return;
	}
	previousPhysics = wi::physics::IsSimulationEnabled();
	wi::physics::SetSimulationEnabled(true);
	renderPath->scene = &session->scene;
	renderPath->camera = &session->camera;
	wi::lua::scene::SetGlobalScene(renderPath->scene);
	wi::lua::scene::SetGlobalCamera(renderPath->camera);
	GetGUI().SetVisible(false);
	wi::renderer::SetDebugDrawEnabled(false);
	wi::input::HidePointer(true);
	wi::backlog::post("[Pixelwolf] Play");
}

void EditorComponent::UpdatePlay(float dt)
{
	using namespace wi::input;
	stopRequested = Press(KEYBOARD_BUTTON_ESCAPE) || !main->is_window_active;
	const bool released = Down(KEYBOARD_BUTTON_TAB) || stopRequested;
	HidePointer(!released);
	stopSessionButton.SetVisible(released);
	if (released)
		stopSessionButton.Update(*this, dt);
	ResizeViewport3D();
	renderPath->colorspace = colorspace;
	renderPath->sdr_white_level = main->canvas.sdr_white_level;
	if (!released)
		session->Update(dt);
	renderPath->Update(released ? 0.f : std::min(dt, 0.05f));
}

void EditorComponent::EndPlay()
{
	stopRequested = playRequested = false;
	if (!session)
		return;
	wi::input::HidePointer(false);
	wi::physics::SetSimulationEnabled(previousPhysics);
	wi::renderer::SetDebugDrawEnabled(true);
	GetGUI().SetVisible(true);
	renderPath->scene = &GetCurrentScene();
	renderPath->camera = &GetCurrentEditorScene().camera;
	wi::lua::scene::SetGlobalScene(renderPath->scene);
	wi::lua::scene::SetGlobalCamera(renderPath->camera);
	session.reset();
	wi::backlog::post("[Pixelwolf] Stop");
}
