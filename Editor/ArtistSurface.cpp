#include "stdafx.h"
#include "ArtistMaterial.h"
#include "ArtistWorkspace.h"

using namespace wi::ecs;
using namespace wi::scene;
using namespace wi::gui;

namespace
{
	constexpr MaterialComponent::TEXTURESLOT maps[] = {MaterialComponent::BASECOLORMAP,
		MaterialComponent::NORMALMAP, MaterialComponent::SURFACEMAP, MaterialComponent::EMISSIVEMAP};
	const char* labels[] = {"Base color","Normal","Surface","Emission"};
}

void ArtistWorkspace::CreateSurface()
{
	surface.Create("Surface",Window::WindowControls::COLLAPSE);
	surface.SetSize({320,224});
	e.componentsWnd.AddWidget(&surface);
	surface.SetVisible(false);
	assignment.Create("Material  ");
	assignment.SetMaxVisibleItemCount(8);
	assignment.OnSelect([this](EventArgs a) {
		auto& scene=e.GetCurrentScene();
		auto m=scene.meshes.GetComponent(mesh);
		if (!m || subset<0 || size_t(subset)>=m->subsets.size() || a.userdata==material ||
			!scene.materials.Contains(a.userdata) || scene.materials.GetComponent(a.userdata)->IsInternal())
			return;
		size_t users=0;
		for (size_t i=0;i<scene.objects.GetCount();++i)
			users+=scene.objects[i].meshID==mesh;
		if (users>1 && !editShared)
		{
			e.PostSaveText("Shared mesh. Choose Make unique or Edit shared first.");
			return;
		}
		pixelwolf::AssignSubset(e, mesh, uint32_t(subset), a.userdata);
	});
	surface.AddWidget(&assignment);
	shader.Create("Shader  ");
	for (auto name : {"Standard PBR","Reflection","Parallax","Anisotropic","Water","Cartoon",
		"Unlit","Cloth","Clear coat","Coated cloth","Terrain blend","Interior"})
		shader.AddItem(name);
	shader.SetInvalidSelectionText("Custom");
	shader.SetMaxVisibleItemCount(6);
	shader.OnSelect([this](EventArgs a) {
		EditMaterial([a](MaterialComponent& mat){
			mat.shaderType=MaterialComponent::SHADERTYPE(a.iValue);
			mat.SetCustomShaderID(-1);
			mat.SetDirty();
		});
	});
	surface.AddWidget(&shader);
	unique.Create("Make unique");
	unique.OnClick([this](EventArgs){MakeUnique();});
	surface.AddWidget(&unique);
	shared.Create("Edit shared");
	shared.OnClick([this](EventArgs){editShared=!editShared;});
	surface.AddWidget(&shared);
	roughness.Create("");
	roughness.SetDescription("Roughness  ");
	roughness.OnInputAccepted([this](EventArgs a){
		EditMaterial([a](MaterialComponent& mat){mat.SetRoughness(std::clamp(a.fValue,0.f,1.f));});
	});
	surface.AddWidget(&roughness);
	metallic.Create("");
	metallic.SetDescription("Metallic  ");
	metallic.OnInputAccepted([this](EventArgs a){
		EditMaterial([a](MaterialComponent& mat){mat.SetMetalness(std::clamp(a.fValue,0.f,1.f));});
	});
	surface.AddWidget(&metallic);
	for (int i=0;i<4;++i)
	{
		slots[i].Create(labels[i]);
		slots[i].OnClick([this,i](EventArgs) {
			wi::helper::FileDialogParams params;
			params.description=labels[i];
			params.multiselect=false;
			params.extensions=wi::resourcemanager::GetSupportedImageExtensions();
			Entity id=material;
			wi::helper::FileDialog(params,[this,i,id](std::string path) {
				wi::eventhandler::Subscribe_Once(wi::eventhandler::EVENT_THREAD_SAFE_POINT,[this,i,id,path](uint64_t) {
					if (!e.session && material==id)
						AssignTexture(i,path);
				});
			});
		});
		surface.AddWidget(&slots[i]);
	}
}

float ArtistWorkspace::Inspector(float width,float y)
{
	heading.SetVisible(enabled);
	if (!enabled)
	{
		surface.SetVisible(false);
		return y;
	}
	heading.SetText("Inspector");
	heading.SetPos({4,4});
	heading.SetSize({width-10,24});
	y+=34;
	auto& scene=e.GetCurrentScene();
	Entity selected=INVALID_ENTITY;
	int index=0;
	if (!e.translator.selected.empty())
	{
		auto& pick=e.translator.selected.back();
		selected=pick.entity;
		index=std::max(0,pick.subsetIndex);
	}
	auto object=scene.objects.GetComponent(selected);
	auto model=object ? scene.meshes.GetComponent(object->meshID) : nullptr;
	Entity id=selected;
	if (model && size_t(index)<model->subsets.size())
		id=model->subsets[index].materialID;
	auto mat=scene.materials.GetComponent(id);
	if (!mat || mat->IsInternal())
	{
		surface.SetVisible(false);
		owner=material=INVALID_ENTITY;
		return y;
	}
	const bool changed=owner!=selected || subset!=index || material!=id;
	if (changed)
		editShared=false;
	owner=selected;
	material=id;
	subset=index;
	mesh=object ? object->meshID : INVALID_ENTITY;
	if (!surface.IsVisible())
		surface.SetVisible(true);
	if (surface.IsCollapsed())
	{
		surface.SetSize({width-4,224});
		surface.SetPos({2,y});
		return y+surface.GetSize().y+4;
	}
	// A merge or undo can replace materials without changing their count.
	size_t visible = 0;
	bool rebuild = changed;
	for (size_t i = 0; i < scene.materials.GetCount(); ++i)
	{
		if (scene.materials[i].IsInternal())
			continue;
		if (visible >= assignment.GetItemCount() || assignment.GetItemUserData(int(visible)) != scene.materials.GetEntity(i))
			rebuild = true;
		++visible;
	}
	if (rebuild || visible != assignment.GetItemCount())
	{
		assignment.ClearItems();
		for (size_t i = 0; i < scene.materials.GetCount(); ++i)
		{
			if (scene.materials[i].IsInternal())
				continue;
			Entity candidate = scene.materials.GetEntity(i);
			auto name = scene.names.GetComponent(candidate);
			assignment.AddItem(name ? name->name : "#"+std::to_string(candidate), candidate);
		}
	}
	assignment.SetSelectedByUserdataWithoutCallback(id);
	assignment.SetEnabled(model && size_t(index)<model->subsets.size());
	shader.SetSelectedWithoutCallback(mat->GetCustomShaderID()>=0 ? -1 : int(mat->shaderType));
	references=0;
	for (size_t i=0;i<scene.objects.GetCount();++i)
	{
		auto m=scene.meshes.GetComponent(scene.objects[i].meshID);
		if (m)
			for (auto& part:m->subsets)
				references+=part.materialID==material;
	}
	surface.SetText("Surface  /  "+std::to_string(references)+" uses");
	shared.SetText(editShared?"Shared editing on":"Edit shared");
	shared.SetEnabled(references>1);
	unique.SetEnabled(assignment.IsEnabled());
	if (roughness.GetState()!=ACTIVE) roughness.SetValue(mat->roughness);
	if (metallic.GetState()!=ACTIVE) metallic.SetValue(mat->metalness);
	surface.SetSize({width-4,224});
	surface.SetPos({2,y});
	auto field=[](Widget& item,float x,float y,float w){
		item.SetSize({w,22});
		item.SetPos({x,y});
	};
	field(assignment,95,5,width-142);
	field(shader,95,32,width-142);
	float half=(width-26)*0.5f;
	field(unique,5,60,half);
	field(shared,half+10,60,half);
	field(roughness,96,88,half-91);
	field(metallic,half+80,88,half-70);
	for(int i=0;i<4;++i)
	{
		field(slots[i],5+(i%2)*(half+5),116+(i/2)*32,half);
		auto& map=mat->textures[maps[i]];
		slots[i].SetText(std::string(labels[i])+(map.name.empty()?"  +":"  *"));
		slots[i].SetTooltip("Drop texture or click to choose\n"+map.name);
	}
	return y+surface.GetSize().y+4;
}

void ArtistWorkspace::EditMaterial(std::function<void(MaterialComponent&)> change)
{
	auto mat=e.GetCurrentScene().materials.GetComponent(material);
	if (!mat)
		return;
	if (references>1 && !editShared)
	{
		e.PostSaveText("Choose Make unique or Edit shared first.");
		return;
	}
	auto& history=e.AdvanceHistory();
	history << EditorComponent::HISTORYOP_COMPONENT_DATA;
	e.RecordEntity(history,material);
	change(*mat);
	e.RecordEntity(history,material);
}

void ArtistWorkspace::AssignTexture(int slot,const std::string& path)
{
	auto mat=e.GetCurrentScene().materials.GetComponent(material);
	if (!mat)
		return;
	auto map=maps[slot];
	auto resource=wi::resourcemanager::Load(path,mat->GetTextureSlotResourceFlags(map));
	if (!resource.IsValid())
		return;
	EditMaterial([&](MaterialComponent& m){
		m.textures[map].name=path;
		m.textures[map].resource=resource;
		m.SetDirty();
	});
}

void ArtistWorkspace::MakeUnique()
{
	auto& scene=e.GetCurrentScene();
	auto obj=scene.objects.GetComponent(owner);
	auto model=scene.meshes.GetComponent(mesh);
	auto mat=scene.materials.GetComponent(material);
	if (!obj || !model || !mat || subset<0 || size_t(subset)>=model->subsets.size())
		return;
	size_t users=0;
	for (size_t i=0;i<scene.objects.GetCount();++i)
		users+=scene.objects[i].meshID==mesh;
	Entity newMat=CreateEntity();
	wi::vector<Entity> ids={users>1?owner:mesh,newMat};
	Entity targetMesh=mesh;
	if (users>1)
	{
		targetMesh=CreateEntity();
		ids.push_back(targetMesh);
	}
	auto& history=e.AdvanceHistory();
	history << EditorComponent::HISTORYOP_COMPONENT_DATA;
	e.RecordEntity(history,ids);
	auto copy=*mat;
	scene.materials.Create(newMat)=std::move(copy);
	scene.names.Create(newMat)="Surface "+std::to_string(newMat);
	if (users>1)
	{
		auto clone=*model;
		scene.meshes.Create(targetMesh)=std::move(clone);
		obj->meshID=targetMesh;
	}
	scene.meshes.GetComponent(targetMesh)->SetSubsetMaterial(subset,newMat);
	e.RecordEntity(history,ids);
	e.componentsWnd.RefreshEntityTree();
}
