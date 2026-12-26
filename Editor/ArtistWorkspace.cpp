#include "stdafx.h"
#include "ArtistWorkspace.h"
#include "TerrainWindow.h"

using namespace wi::gui;
using namespace wi::ecs;
using namespace wi::scene;

void ArtistWorkspace::Create()
{
	using Controls = Window::WindowControls;
	tools.Create("Scene tools", Controls::DISABLE_TITLE_BAR);
	hierarchy.Create("Hierarchy", Controls::RESIZE_RIGHT);
	hierarchy.SetSize({240, 500});
	auto& gui = e.GetGUI();
	gui.AddWidget(&hierarchy);
	gui.AddWidget(&windows);
	gui.AddWidget(&tools);
	auto button = [&](Button& b, const char* name, auto callback) {
		b.Create(name);
		b.OnClick([callback](EventArgs) { callback(); });
		tools.AddWidget(&b);
	};
	button(undo, "Undo", [this] { e.ConsumeHistoryOperation(true); });
	button(redo, "Redo", [this] { e.ConsumeHistoryOperation(false); });
	button(duplicate, "Duplicate", [this] { duplicateRequested = true; });
	const char* names[] = {"Select", "Move", "Rotate", "Scale"};
	for (int i = 0; i < 4; ++i)
		button(modes[i], names[i], [this,i] {
			e.translator.isTranslator = i == 1;
			e.translator.isRotator = i == 2;
			e.translator.isScalator = i == 3;
		});
	button(axes, "World", [this] {
		e.translator.isLocalSpace = !e.translator.isLocalSpace;
		e.UpdateLocalGlobalButton();
	});
	snap.Create("");
	for (auto name : {"Free", "Grid", "Surface"})
		snap.AddItem(name);
	snap.SetTooltip("Snap mode. Hold Ctrl for grid or Shift for surface while moving.");
	snap.OnSelect([this](EventArgs a) {
		e.translator.gridSnap = a.iValue == 1;
		e.translator.surfaceSnap = a.iValue == 2;
	});
	tools.AddWidget(&snap);
	step.Create("");
	step.SetTooltip("Translation grid spacing in metres");
	step.OnInputAccepted([this](EventArgs a) {
		if (a.fValue > 0 && std::isfinite(a.fValue))
			e.translator.translate_snap = std::clamp(a.fValue, 0.001f, 1000.f);
	});
	tools.AddWidget(&step);
	world.Create("");
	world.SetInvalidSelectionText("World");
	world.SetFixedDropWidth(190);
	for (auto name : {"Terrain", "Vegetation", "Sky and weather", "Directional light", "Point light", "Paint and sculpt"})
		world.AddItem(name);
	world.SetSelectedWithoutCallback(-1);
	world.OnSelect([this](EventArgs a) {
		world.SetSelectedWithoutCallback(-1);
		wi::eventhandler::Subscribe_Once(wi::eventhandler::EVENT_THREAD_SAFE_POINT,
			[this,a](uint64_t) { World(a.iValue); });
	});
	tools.AddWidget(&world);
	button(assets, "Assets", [this] { assetsOpen = !assetsOpen; });
	windows.Create("");
	windows.SetInvalidSelectionText("Window");
	windows.SetFixedDropWidth(215);
	for (auto name : {"Project folder", "Toggle hierarchy", "Toggle inspector", "Toggle assets", "Content Browser",
		"Material browser", "Camera", "Graphics", "General", "Project Creator", "Classic layout", "Artist layout", "Reset layout",
		"Refresh assets", "Import models or images"})
		windows.AddItem(name);
	windows.SetSelectedWithoutCallback(-1);
	windows.OnSelect([this](EventArgs a) {
		windows.SetSelectedWithoutCallback(-1);
		wi::eventhandler::Subscribe_Once(wi::eventhandler::EVENT_THREAD_SAFE_POINT,
			[this,a](uint64_t) { Command(a.iValue); });
	});
	create.Create("");
	create.SetInvalidSelectionText("+ Create");
	create.SetFixedDropWidth(220);
	for (int i = 0; i < e.newEntityCombo.GetItemCount(); ++i)
		create.AddItem(e.newEntityCombo.GetItemText(i));
	create.SetSelectedWithoutCallback(-1);
	create.OnSelect([this](EventArgs a) {
		create.SetSelectedWithoutCallback(-1);
		e.newEntityCombo.SetSelected(a.iValue);
	});
	hierarchy.AddWidget(&create);
	heading.Create("Inspector");
	e.componentsWnd.AddWidget(&heading);
	CreateBrowser();
	CreateSurface();
	assetsOpen = e.GetLogicalHeight() >= 800;
	SetLayout(!e.main->config.GetSection("layout").GetBool("classic"));
}

void ArtistWorkspace::SetLayout(bool artist)
{
	auto& c = e.componentsWnd;
	if (artist != enabled)
	{
		if (artist)
			treeHeight = c.entityTree.GetSize().y;
		Window& src = artist ? static_cast<Window&>(c) : hierarchy;
		Window& dst = artist ? hierarchy : static_cast<Window&>(c);
		Widget* widgets[] = { &c.entityTree, &c.filterInput, &c.filterCaseCheckBox, &c.filterCombo };
		for (auto widget : widgets)
		{
			src.RemoveWidget(widget);
			widget->Detach();
			dst.AddWidget(widget);
		}
		if (!artist)
			c.entityTree.SetSize({300, treeHeight});
	}
	enabled = artist;
	tools.SetVisible(enabled);
	heading.SetVisible(enabled);
	surface.SetVisible(false);
	c.SetVisible(true);
	e.main->config.GetSection("layout").Set("classic", !enabled);
	Layout();
}

void ArtistWorkspace::Command(int index)
{
	switch (index)
	{
	case 0: project.SetVisible(true); break;
	case 1: hierarchyOpen = !hierarchyOpen; break;
	case 2: e.componentsWnd.SetVisible(!e.componentsWnd.IsVisible()); break;
	case 3: assetsOpen = !assetsOpen; break;
	case 4:
		e.contentBrowserWnd.RefreshContent();
		e.contentBrowserWnd.SetEnabled(true);
		e.contentBrowserWnd.SetVisible(true);
		break;
	case 9: e.projectCreatorWnd.SetVisible(true); break;
	case 13: Scan(); break;
	case 14: ImportFiles(); break;
	case 10: SetLayout(false); break;
	case 11: SetLayout(true); break;
	case 12:
		hierarchyOpen = true;
		assetsOpen = e.GetLogicalHeight() >= 800;
		hierarchy.SetSize({240, 500});
		shelf.SetSize({600, 230});
		e.componentsWnd.SetSize({330, 500});
		SetLayout(true);
		break;
	}
	if ((index >= 5 && index <= 8) || index == 12)
	{
		e.materialPickerWnd.SetVisible(index == 5);
		if (index == 5)
			e.materialPickerWnd.RecreateButtons();
		e.cameraWnd.SetVisible(index == 6);
		e.graphicsWnd.SetVisible(index == 7);
		e.generalWnd.SetVisible(index == 8);
		e.paintToolWnd.SetVisible(false);
	}
}

void ArtistWorkspace::World(int index)
{
	auto& scene = e.GetCurrentScene();
	auto& c = e.componentsWnd;
	c.SetVisible(true);
	if (index == 5)
	{
		e.generalWnd.SetVisible(false);
		e.cameraWnd.SetVisible(false);
		e.graphicsWnd.SetVisible(false);
		e.materialPickerWnd.SetVisible(false);
		e.paintToolWnd.SetVisible(true);
		return;
	}
	Entity id = INVALID_ENTITY;
	if (index < 2 && scene.terrains.GetCount())
		id = scene.terrains.GetEntity(0);
	if (index == 2 && scene.weathers.GetCount())
		id = scene.weathers.GetEntity(0);
	if (id != INVALID_ENTITY)
	{
		e.ClearSelected();
		e.AddSelected(id);
		c.RefreshEntityTree();
	}
	else
	{
		const char* names[] = {"Terrain ", "Terrain ", "Weather ", "Directional Light ", "Point Light "};
		for (int i = 0; i < e.newEntityCombo.GetItemCount(); ++i)
			if (e.newEntityCombo.GetItemText(i).find(names[index]) == 0)
			{
				e.newEntityCombo.SetSelected(i);
				break;
			}
	}
	if (index < 2)
	{
		c.terrainWnd.SetCollapsed(false);
		c.terrainWnd.propsWindow->SetCollapsed(index != 1);
	}
	else if (index == 2)
		c.weatherWnd.SetCollapsed(false);
	else
		c.lightWnd.SetCollapsed(false);
}

void ArtistWorkspace::Layout()
{
	const float w = e.GetLogicalWidth(), h = e.GetLogicalHeight();
	auto& c = e.componentsWnd;
	auto& tr = e.translator;
	auto& tab = e.GetCurrentEditorScene();
	auto place = [](Widget& control, float x, float y, float width, float height = 24) {
		control.SetPos({x,y});
		control.SetSize({width,height});
	};
	const float y = e.topmenuWnd.GetSize().y;
	bool options = e.generalWnd.IsVisible() || e.cameraWnd.IsVisible() || e.graphicsWnd.IsVisible() ||
		e.paintToolWnd.IsVisible() || e.materialPickerWnd.IsVisible();
	bool showTree = enabled && hierarchyOpen && !options && w >= 960;
	if (hierarchy.IsVisible() != showTree)
		hierarchy.SetVisible(showTree);
	left = showTree ? std::clamp(hierarchy.scale_local.x, 175.f, w * 0.28f) : 0;
	bottom = 0;
	if (!enabled)
	{
		shelf.SetVisible(false);
		if (project.IsVisible())
			place(project, std::max(0.f,(w-540)/2), std::max(y,(h-240)/2), 540, 240);
		place(windows, w - 135, h - 34, 105);
		return;
	}

	const float top = y + Top();
	place(tools, 0, y, std::max(1.f, w - 130), Top());
	place(windows, w - 127, y + 5, 100);
	float x = 6;
	auto tool = [&](Widget& item, float width, bool show = true) {
		item.SetVisible(show);
		if (!show)
			return;
		place(item, x, 5, width);
		x += width + 5;
	};
	tool(undo, 56);
	tool(redo, 56);
	undo.SetEnabled(tab.historyPos >= 0);
	redo.SetEnabled(tab.historyPos + 1 < int(tab.history.size()));
	tool(duplicate, 90, w >= 1140);
	duplicate.SetEnabled(!tr.selected.empty());
	x += 10;
	int mode = tr.isTranslator ? 1 : tr.isRotator ? 2 : tr.isScalator ? 3 : 0;
	for (int i = 0; i < 4; ++i)
	{
		tool(modes[i], 62, w >= 980);
		modes[i].SetColor(i == mode ? wi::Color(27,125,144,255) : wi::Color(46,60,79,255), IDLE);
	}
	tool(axes, 65, w >= 980);
	axes.SetText(tr.isLocalSpace ? "Local" : "Global");
	tool(snap, 83, w >= 750);
	if (w>=750) x+=24;
	tool(step, 55, w >= 1140);
	if (step.GetState() != ACTIVE)
		step.SetValue(tr.translate_snap);
	x += 10;
	tool(world, 89);
	x+=24;
	tool(assets, 83);
	assets.SetText(assetsOpen ? "Assets  -" : "Assets  +");
	tool(choose, 90, w >= 1210);
	tool(import, 80, w >= 1280);

	float right = c.IsVisible() ? std::clamp(c.scale_local.x, 285.f, std::max(285.f, w*0.38f)) : 0;
	if (right > 0)
		place(c, w-right, top, right, h-top);
	if (showTree)
	{
		place(hierarchy, 0, top, left, h-top);
		const float width = left - 12;
		place(create, 5, 4, width);
		place(c.filterInput, 27, 34, width-83, 21);
		place(c.filterCaseCheckBox, width-53, 34, 23, 21);
		place(c.filterCombo, width-27, 34, 26, 21);
		place(c.entityTree, 3, 60, width, std::max(80.f,h-top-94));
	}

	const float space = w-left-right;
	const bool visible = assetsOpen && !options && space >= 540 && h > 520;
	if (shelf.IsVisible() != visible)
		shelf.SetVisible(visible);
	if (visible)
	{
		bottom = std::clamp(shelf.scale_local.y, 185.f, std::max(185.f,h * 0.46f));
		place(shelf, left, h-bottom, space, bottom);
		LayoutBrowser(space);
	}
	else
		drag = -1;
	if (project.IsVisible())
		place(project, std::max(0.f,(w-540)/2), std::max(top,(h-240)/2), 540, 240);
}
