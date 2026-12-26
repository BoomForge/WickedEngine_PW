#include "stdafx.h"
#include "WeatherWindow.h"
#include "ArtistHistory.h"
#include "WorldHistory.h"

using namespace wi::ecs;
using namespace wi::scene;
using namespace wi::graphics;

namespace
{
	void RefreshEnvironment(Scene& scene)
	{
		scene.ocean = {};
		for (size_t i = 0; i < scene.probes.GetCount(); ++i)
			scene.probes[i].SetDirty();
	}

	// Keep resources as well as names for presets and map changes.
	struct WeatherState
	{
		Entity id;
		WeatherComponent weather;
		bool SameTargets(const WeatherState& other) const { return id == other.id; }
		static void Restore(Scene& scene, const WeatherState& state)
		{
			if (auto* target = scene.weathers.GetComponent(state.id))
			{
				*target = state.weather;
				RefreshEnvironment(scene);
			}
		}
	};

	auto WeatherAction(WeatherWindow& window, std::function<void(wi::gui::EventArgs)> edit)
	{
		return [&window, edit, gesture = pixelwolf::WorldGesture<WeatherState>{}](wi::gui::EventArgs args) mutable {
			gesture.BeginSample();
			auto* target = window.editor->GetCurrentScene().weathers.GetComponent(window.entity);
			if (!target)
				return;
			WeatherState before{window.entity, *target};
			edit(args);
			gesture.Commit(*window.editor, std::move(before), {window.entity, *target}, WeatherState::Restore);
		};
	}

	// Most controls edit a single scalar. Store it in the component's units,
	// including sky rotation in radians, and replay the same ocean reset.
	enum class ScalarMode { Direct, Degrees, RebuildOcean };
	template<ScalarMode mode = ScalarMode::Direct, typename Field>
	auto WeatherScalar(WeatherWindow& window, Field field)
	{
		static_assert(std::is_empty_v<Field>);
		static const auto access = field;
		return [&window, gesture = pixelwolf::SliderGesture{}](wi::gui::EventArgs args) mutable {
			auto* target = window.editor->GetCurrentScene().weathers.GetComponent(window.entity);
			if (!target)
				return;
			auto& current = access(*target);
			float value = args.fValue;
			if constexpr (std::is_integral_v<std::remove_reference_t<decltype(current)>>)
				value = float(args.iValue);
			else if constexpr (mode == ScalarMode::Degrees)
				value = wi::math::DegreesToRadians(value);

			gesture.Apply(*window.editor, [](Scene& scene, Entity id, float v) {
				if (auto* weather = scene.weathers.GetComponent(id))
				{
					auto& dest = access(*weather);
					dest = static_cast<std::remove_reference_t<decltype(dest)>>(v);
					if constexpr (mode == ScalarMode::RebuildOcean)
						scene.ocean = {};
				}
			}, value, {window.entity}, {float(current)});
		};
	}
}

void WeatherWindow::Create(EditorComponent* _editor)
{
	editor = _editor;
	wi::gui::Window::Create(ICON_WEATHER " Weather", wi::gui::Window::WindowControls::COLLAPSE | wi::gui::Window::WindowControls::CLOSE | wi::gui::Window::WindowControls::FIT_ALL_WIDGETS_VERTICAL);
	SetSize(XMFLOAT2(660, 2140));

	closeButton.SetTooltip("Delete WeatherComponent");
	OnClose([=](wi::gui::EventArgs args) {

		wi::Archive& archive = editor->AdvanceHistory();
		archive << EditorComponent::HISTORYOP_COMPONENT_DATA;
		editor->RecordEntity(archive, entity);

		editor->GetCurrentScene().weathers.Remove(entity);

		editor->RecordEntity(archive, entity);

		editor->componentsWnd.RefreshEntityTree();
		});

	float x = 150;
	float y = 0;
	float hei = 18;
	float step = hei + 2;
	float wid = 110;


	float mod_x = 10;

	primaryButton.Create("Set as primary weather");
	primaryButton.SetTooltip("This will be set as the primary weather used in rendering");
	primaryButton.SetPos(XMFLOAT2(mod_x, y));
	primaryButton.OnClick([=](wi::gui::EventArgs args) {

		Scene& scene = editor->GetCurrentScene();
		if (!scene.weathers.Contains(entity))
			return;
		const size_t current = scene.weathers.GetIndex(entity);
		if (current == 0)
			return;
		editor->AdvanceHistory() << EditorComponent::HISTORYOP_WORLD;
		editor->GetCurrentEditorScene().history.back().restoreWorld = [id = entity, current](Scene& target, bool undo) {
			if (!target.weathers.Contains(id) || current >= target.weathers.GetCount())
				return;
			target.weathers.MoveItem(target.weathers.GetIndex(id), undo ? current : 0);
			RefreshEnvironment(target);
		};
		scene.weathers.MoveItem(current, 0);
		RefreshEnvironment(scene);
		});
	AddWidget(&primaryButton);

	colorComboBox.Create("Color picker mode: ");
	colorComboBox.SetPos(XMFLOAT2(x, y += step));
	colorComboBox.AddItem("Ambient color");
	colorComboBox.AddItem("Horizon color");
	colorComboBox.AddItem("Zenith color");
	colorComboBox.AddItem("Ocean color");
	colorComboBox.AddItem("Ocean extinction");
	colorComboBox.AddItem("Cloud color 1");
	colorComboBox.AddItem("Cloud color 2");
	colorComboBox.AddItem("Cloud extinction 1");
	colorComboBox.AddItem("Cloud extinction 2");
	colorComboBox.AddItem("Rain color");
	colorComboBox.SetTooltip("Choose the destination data of the color picker.");
	colorComboBox.SetMaxVisibleItemCount(100);
	AddWidget(&colorComboBox);

	colorPicker.Create("Color", wi::gui::Window::WindowControls::NONE);
	colorPicker.SetPos(XMFLOAT2(mod_x, y += step));
	colorPicker.SetVisible(false);
	colorPicker.SetEnabled(true);
	colorPicker.OnColorChanged(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		switch (colorComboBox.GetSelected())
		{
		default:
		case 0:
			weather.ambient = args.color.toFloat3();
			break;
		case 1:
			weather.horizon = args.color.toFloat3();
			break;
		case 2:
			weather.zenith = args.color.toFloat3();
			break;
		case 3:
			weather.oceanParameters.waterColor = args.color.toFloat4();
			break;
		case 4:
			weather.oceanParameters.extinctionColor = args.color.toFloat4();
			break;
		case 5:
			weather.volumetricCloudParameters.layerFirst.albedo = args.color.toFloat3();
			break;
		case 6:
			weather.volumetricCloudParameters.layerSecond.albedo = args.color.toFloat3();
			break;
		case 7:
			weather.volumetricCloudParameters.layerFirst.extinctionCoefficient = args.color.toFloat3();
			break;
		case 8:
			weather.volumetricCloudParameters.layerSecond.extinctionCoefficient = args.color.toFloat3();
			break;
		case 9:
			weather.rain_color = args.color.toFloat4();
			break;
		}
		}));
	AddWidget(&colorPicker);

	y += colorPicker.GetScale().y + 5;

	float mod_wid = colorPicker.GetScale().x;
	colorComboBox.SetSize(XMFLOAT2(mod_wid - x + mod_x - hei - 1, hei));
	primaryButton.SetSize(XMFLOAT2(mod_wid, hei));

	overrideFogColorCheckBox.Create("Override fog color: ");
	overrideFogColorCheckBox.SetTooltip("If enabled, the fog color will be always taken from Horizon Color, even if the sky is realistic");
	overrideFogColorCheckBox.SetSize(XMFLOAT2(hei, hei));
	overrideFogColorCheckBox.SetPos(XMFLOAT2(x, y));
	overrideFogColorCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetOverrideFogColor(args.bValue);
		}));
	AddWidget(&overrideFogColorCheckBox);

	heightFogCheckBox.Create("Height fog: ");
	heightFogCheckBox.SetSize(XMFLOAT2(hei, hei));
	heightFogCheckBox.SetPos(XMFLOAT2(x, y));
	heightFogCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetHeightFog(args.bValue);
		}));
	AddWidget(&heightFogCheckBox);

	fogStartSlider.Create(0, 5000, 0, 100000, "Fog Start: ");
	fogStartSlider.SetSize(XMFLOAT2(wid, hei));
	fogStartSlider.SetPos(XMFLOAT2(x, y += step));
	fogStartSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.fogStart; }));
	AddWidget(&fogStartSlider);

	fogDensitySlider.Create(0, 0.05f, 0.01f, 10000, "Fog Density: ");
	fogDensitySlider.SetSize(XMFLOAT2(wid, hei));
	fogDensitySlider.SetPos(XMFLOAT2(x, y += step));
	fogDensitySlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.fogDensity; }));
	AddWidget(&fogDensitySlider);

	fogHeightStartSlider.Create(-100, 100, 1, 10000, "Fog Height Start: ");
	fogHeightStartSlider.SetSize(XMFLOAT2(wid, hei));
	fogHeightStartSlider.SetPos(XMFLOAT2(x, y += step));
	fogHeightStartSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.fogHeightStart; }));
	AddWidget(&fogHeightStartSlider);

	fogHeightEndSlider.Create(-100, 100, 3, 10000, "Fog Height End: ");
	fogHeightEndSlider.SetSize(XMFLOAT2(wid, hei));
	fogHeightEndSlider.SetPos(XMFLOAT2(x, y += step));
	fogHeightEndSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.fogHeightEnd; }));
	AddWidget(&fogHeightEndSlider);

	gravitySlider.Create(-20, 20, -10, 10000, "Gravity: ");
	gravitySlider.SetTooltip("Set the gravity factor on Y (vertical) axis for physics.");
	gravitySlider.SetSize(XMFLOAT2(wid, hei));
	gravitySlider.SetPos(XMFLOAT2(x, y += step));
	gravitySlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.gravity.y; }));
	AddWidget(&gravitySlider);

	windSpeedSlider.Create(0.0f, 4.0f, 1.0f, 10000, "Wind Speed: ");
	windSpeedSlider.SetSize(XMFLOAT2(wid, hei));
	windSpeedSlider.SetPos(XMFLOAT2(x, y += step));
	windSpeedSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.windSpeed; }));
	AddWidget(&windSpeedSlider);

	windMagnitudeSlider.Create(0.0f, 0.2f, 0.0f, 10000, "Wind Magnitude: ");
	windMagnitudeSlider.SetSize(XMFLOAT2(wid, hei));
	windMagnitudeSlider.SetPos(XMFLOAT2(x, y += step));
	windMagnitudeSlider.OnSlide(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		UpdateWind();
		}));
	AddWidget(&windMagnitudeSlider);

	windDirectionSlider.Create(0, 1, 0, 10000, "Wind Direction: ");
	windDirectionSlider.SetSize(XMFLOAT2(wid, hei));
	windDirectionSlider.SetPos(XMFLOAT2(x, y += step));
	windDirectionSlider.OnSlide(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		UpdateWind();
	}));
	AddWidget(&windDirectionSlider);

	windWaveSizeSlider.Create(0, 1, 0, 10000, "Wind Wave Size: ");
	windWaveSizeSlider.SetSize(XMFLOAT2(wid, hei));
	windWaveSizeSlider.SetPos(XMFLOAT2(x, y += step));
	windWaveSizeSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.windWaveSize; }));
	AddWidget(&windWaveSizeSlider);

	windRandomnessSlider.Create(0, 10, 5, 10000, "Wind Randomness: ");
	windRandomnessSlider.SetSize(XMFLOAT2(wid, hei));
	windRandomnessSlider.SetPos(XMFLOAT2(x, y += step));
	windRandomnessSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.windRandomness; }));
	AddWidget(&windRandomnessSlider);

	skyExposureSlider.Create(0, 4, 1, 10000, "Sky Exposure: ");
	skyExposureSlider.SetSize(XMFLOAT2(wid, hei));
	skyExposureSlider.SetPos(XMFLOAT2(x, y += step));
	skyExposureSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.skyExposure; }));
	AddWidget(&skyExposureSlider);

	starsSlider.Create(0, 1, 0.5f, 10000, "Stars: ");
	starsSlider.SetTooltip("Amount of stars in the night sky (0 to disable). \nIt will only work with the realistic sky enabled. \nThey will be more visible at night time.");
	starsSlider.SetSize(XMFLOAT2(wid, hei));
	starsSlider.SetPos(XMFLOAT2(x, y += step));
	starsSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.stars; }));
	AddWidget(&starsSlider);

	skyRotationSlider.Create(0, 360, 0, 10000, "Sky Texture Rotation: ");
	skyRotationSlider.SetTooltip("Rotate the sky texture horizontally. (If using a sky texture)");
	skyRotationSlider.SetSize(XMFLOAT2(wid, hei));
	skyRotationSlider.SetPos(XMFLOAT2(x, y += step));
	skyRotationSlider.OnSlide(WeatherScalar<ScalarMode::Degrees>(*this, [](WeatherComponent& w) -> auto& { return w.sky_rotation; }));
	AddWidget(&skyRotationSlider);

	rainAmountSlider.Create(0, 1, 0, 10000, "Rain Amount: ");
	rainAmountSlider.SetTooltip("Set the amount of rain effect. 0 = disabled, 1 = heavy rain");
	rainAmountSlider.SetSize(XMFLOAT2(wid, hei));
	rainAmountSlider.SetPos(XMFLOAT2(x, y += step));
	rainAmountSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.rain_amount; }));
	AddWidget(&rainAmountSlider);

	rainLengthSlider.Create(0, 0.1f, 0, 10000, "Rain Length: ");
	rainLengthSlider.SetTooltip("The elongation of rain particles in the direction of their motion.");
	rainLengthSlider.SetSize(XMFLOAT2(wid, hei));
	rainLengthSlider.SetPos(XMFLOAT2(x, y += step));
	rainLengthSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.rain_length; }));
	AddWidget(&rainLengthSlider);

	rainSpeedSlider.Create(0, 2, 0, 10000, "Rain Speed: ");
	rainSpeedSlider.SetTooltip("The downward speed of rain particles. The final speed will be modulated by the wind direction and speed as well.");
	rainSpeedSlider.SetSize(XMFLOAT2(wid, hei));
	rainSpeedSlider.SetPos(XMFLOAT2(x, y += step));
	rainSpeedSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.rain_speed; }));
	AddWidget(&rainSpeedSlider);

	rainScaleSlider.Create(0.005f, 0.1f, 0, 10000, "Rain Scale: ");
	rainScaleSlider.SetTooltip("The overall size of rain particles.");
	rainScaleSlider.SetSize(XMFLOAT2(wid, hei));
	rainScaleSlider.SetPos(XMFLOAT2(x, y += step));
	rainScaleSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.rain_scale; }));
	AddWidget(&rainScaleSlider);

	rainSplashScaleSlider.Create(0, 1, 0, 10000, "Rain Splash Scale: ");
	rainSplashScaleSlider.SetTooltip("The size of rain particles when they hit the ground.");
	rainSplashScaleSlider.SetSize(XMFLOAT2(wid, hei));
	rainSplashScaleSlider.SetPos(XMFLOAT2(x, y += step));
	rainSplashScaleSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.rain_splash_scale; }));
	AddWidget(&rainSplashScaleSlider);

	realisticskyCheckBox.Create("Realistic sky: ");
	realisticskyCheckBox.SetTooltip("Physically based sky rendering model.\nNote that realistic sky requires a sun (directional light) to be visible.");
	realisticskyCheckBox.SetSize(XMFLOAT2(hei, hei));
	realisticskyCheckBox.SetPos(XMFLOAT2(x, y += step));
	realisticskyCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetRealisticSky(args.bValue);
		}));
	AddWidget(&realisticskyCheckBox);

	aerialperspectiveCheckBox.Create("Aerial Perspective: ");
	aerialperspectiveCheckBox.SetTooltip("Additional calculations for realistic sky to enable atmospheric effects for objects and other drawn effects.");
	aerialperspectiveCheckBox.SetSize(XMFLOAT2(hei, hei));
	aerialperspectiveCheckBox.SetPos(XMFLOAT2(x, y += step));
	aerialperspectiveCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetRealisticSkyAerialPerspective(args.bValue);
		}));
	AddWidget(&aerialperspectiveCheckBox);

	realisticskyHighQualityCheckBox.Create("High Quality Sky: ");
	realisticskyHighQualityCheckBox.SetTooltip("Skip LUT for more accurate sky and aerial perspective. This also enables shadowmaps to affect sky calculations. \nNote: For volumetric shadows to be visible, increase shadowmap boundary and/or enable cloud shadows.");
	realisticskyHighQualityCheckBox.SetSize(XMFLOAT2(hei, hei));
	realisticskyHighQualityCheckBox.SetPos(XMFLOAT2(x, y += step));
	realisticskyHighQualityCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetRealisticSkyHighQuality(args.bValue);
		}));
	AddWidget(&realisticskyHighQualityCheckBox);

	realisticskyReceiveShadowCheckBox.Create("Sky Receive Shadow: ");
	realisticskyReceiveShadowCheckBox.SetTooltip("Realistic sky to recieve shadow from objects with shadow maps.");
	realisticskyReceiveShadowCheckBox.SetSize(XMFLOAT2(hei, hei));
	realisticskyReceiveShadowCheckBox.SetPos(XMFLOAT2(x, y += step));
	realisticskyReceiveShadowCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetRealisticSkyReceiveShadow(args.bValue);
		}));
	AddWidget(&realisticskyReceiveShadowCheckBox);

	volumetricCloudsCheckBox.Create("Volumetric Clouds: ");
	volumetricCloudsCheckBox.SetTooltip("Enable volumetric cloud rendering, which is separate from the simple cloud parameters.");
	volumetricCloudsCheckBox.SetSize(XMFLOAT2(hei, hei));
	volumetricCloudsCheckBox.SetPos(XMFLOAT2(x, y += step));
	volumetricCloudsCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetVolumetricClouds(args.bValue);
		}));
	AddWidget(&volumetricCloudsCheckBox);

	volumetricCloudsReceiveShadowCheckBox.Create("Cloud Receive Shadow: ");
	volumetricCloudsReceiveShadowCheckBox.SetTooltip("Clouds to recieve shadow from objects with shadow maps.");
	volumetricCloudsReceiveShadowCheckBox.SetSize(XMFLOAT2(hei, hei));
	volumetricCloudsReceiveShadowCheckBox.SetPos(XMFLOAT2(x, y += step));
	volumetricCloudsReceiveShadowCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetVolumetricCloudsReceiveShadow(args.bValue);
		}));
	AddWidget(&volumetricCloudsReceiveShadowCheckBox);

	volumetricCloudsCastShadowCheckBox.Create("Cast Shadow: ");
	volumetricCloudsCastShadowCheckBox.SetTooltip("Compute shadows for volumetric clouds that will be used for geometry and lighting.");
	volumetricCloudsCastShadowCheckBox.SetSize(XMFLOAT2(hei, hei));
	volumetricCloudsCastShadowCheckBox.SetPos(XMFLOAT2(x, y += step));
	volumetricCloudsCastShadowCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetVolumetricCloudsCastShadow(args.bValue);
		}));
	AddWidget(&volumetricCloudsCastShadowCheckBox);

	cloudStartHeightSlider.Create(500.0f, 2500.0f, 1500.0f, 1000.0f, "Cloud start height: ");
	cloudStartHeightSlider.SetTooltip("This tells how many meters above the surface the cloud system should appear");
	cloudStartHeightSlider.SetSize(XMFLOAT2(wid, hei));
	cloudStartHeightSlider.SetPos(XMFLOAT2(x, y += step));
	cloudStartHeightSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.cloudStartHeight; }));
	AddWidget(&cloudStartHeightSlider);

	cloudThicknessSlider.Create(0.0f, 8000.0f, 5000.0f, 1000.0f, "Cloud thickness: ");
	cloudThicknessSlider.SetTooltip("Specify the cloud system thickness, so from the start height plus additional thickness on top");
	cloudThicknessSlider.SetSize(XMFLOAT2(wid, hei));
	cloudThicknessSlider.SetPos(XMFLOAT2(x, y += step));
	cloudThicknessSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.cloudThickness; }));
	AddWidget(&cloudThicknessSlider);

	skewAlongWindDirectionFirstSlider.Create(0.0f, 2000.0f, 700.0f, 1000.0f, "Skew noise 1: ");
	skewAlongWindDirectionFirstSlider.SetTooltip("Adjust the skew on noise alone");
	skewAlongWindDirectionFirstSlider.SetSize(XMFLOAT2(wid, hei));
	skewAlongWindDirectionFirstSlider.SetPos(XMFLOAT2(x, y += step));
	skewAlongWindDirectionFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.skewAlongWindDirection; }));
	AddWidget(&skewAlongWindDirectionFirstSlider);

	totalNoiseScaleFirstSlider.Create(0.0f, 0.002f, 0.0006f, 1000.0f, "Total noise scale 1: ");
	totalNoiseScaleFirstSlider.SetTooltip("Total scale adjusts base noise, detail noise and curl noise");
	totalNoiseScaleFirstSlider.SetSize(XMFLOAT2(wid, hei));
	totalNoiseScaleFirstSlider.SetPos(XMFLOAT2(x, y += step));
	totalNoiseScaleFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.totalNoiseScale; }));
	AddWidget(&totalNoiseScaleFirstSlider);

	curlScaleFirstSlider.Create(0.0f, 1.0f, 0.3f, 1000.0f, "Curl scale 1: ");
	curlScaleFirstSlider.SetSize(XMFLOAT2(wid, hei));
	curlScaleFirstSlider.SetPos(XMFLOAT2(x, y += step));
	curlScaleFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.curlScale; }));
	AddWidget(&curlScaleFirstSlider);

	curlNoiseHeightFractionFirstSlider.Create(0.0f, 25.0f, 5.0f, 1000.0f, "Curl height 1: ");
	curlNoiseHeightFractionFirstSlider.SetTooltip("Higher values pulls the curl more towards bottom");
	curlNoiseHeightFractionFirstSlider.SetSize(XMFLOAT2(wid, hei));
	curlNoiseHeightFractionFirstSlider.SetPos(XMFLOAT2(x, y += step));
	curlNoiseHeightFractionFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.curlNoiseHeightFraction; }));
	AddWidget(&curlNoiseHeightFractionFirstSlider);

	curlNoiseModifierFirstSlider.Create(0.0f, 1000.0f, 500.0f, 1000.0f, "Curl modifier 1: ");
	curlNoiseModifierFirstSlider.SetSize(XMFLOAT2(wid, hei));
	curlNoiseModifierFirstSlider.SetPos(XMFLOAT2(x, y += step));
	curlNoiseModifierFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.curlNoiseModifier; }));
	AddWidget(&curlNoiseModifierFirstSlider);

	detailScaleFirstSlider.Create(0.0f, 5.0f, 4.0f, 1000.0f, "Detail scale 1: ");
	detailScaleFirstSlider.SetSize(XMFLOAT2(wid, hei));
	detailScaleFirstSlider.SetPos(XMFLOAT2(x, y += step));
	detailScaleFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.detailScale; }));
	AddWidget(&detailScaleFirstSlider);

	detailNoiseHeightFractionFirstSlider.Create(0.0f, 25.0f, 10.0f, 1000.0f, "Detail height 1: ");
	detailNoiseHeightFractionFirstSlider.SetTooltip("Higher values pulls the detail more towards bottom");
	detailNoiseHeightFractionFirstSlider.SetSize(XMFLOAT2(wid, hei));
	detailNoiseHeightFractionFirstSlider.SetPos(XMFLOAT2(x, y += step));
	detailNoiseHeightFractionFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.detailNoiseHeightFraction; }));
	AddWidget(&detailNoiseHeightFractionFirstSlider);

	detailNoiseModifierFirstSlider.Create(0.0f, 1.0f, 0.3f, 1000.0f, "Detail modifier 1: ");
	detailNoiseModifierFirstSlider.SetSize(XMFLOAT2(wid, hei));
	detailNoiseModifierFirstSlider.SetPos(XMFLOAT2(x, y += step));
	detailNoiseModifierFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.detailNoiseModifier; }));
	AddWidget(&detailNoiseModifierFirstSlider);

	skewAlongCoverageWindDirectionFirstSlider.Create(0.0f, 3500.0f, 2500.0f, 1000.0f, "Skew coverage 1: ");
	skewAlongCoverageWindDirectionFirstSlider.SetTooltip("This pulls the entire clouds towards the wind direction along height");
	skewAlongCoverageWindDirectionFirstSlider.SetSize(XMFLOAT2(wid, hei));
	skewAlongCoverageWindDirectionFirstSlider.SetPos(XMFLOAT2(x, y += step));
	skewAlongCoverageWindDirectionFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.skewAlongCoverageWindDirection; }));
	AddWidget(&skewAlongCoverageWindDirectionFirstSlider);

	weatherScaleFirstSlider.Create(0.0f, 0.0001f, 0.000025f, 1000.0f, "Weather scale 1: ");
	weatherScaleFirstSlider.SetTooltip("Scales the weather map that controls coverage, type and rain");
	weatherScaleFirstSlider.SetSize(XMFLOAT2(wid, hei));
	weatherScaleFirstSlider.SetPos(XMFLOAT2(x, y += step));
	weatherScaleFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.weatherScale; }));
	AddWidget(&weatherScaleFirstSlider);

	coverageAmountFirstSlider.Create(0.0f, 10.0f, 1.0f, 1000.0f, "Coverage amount 1: ");
	coverageAmountFirstSlider.SetTooltip("Adjust the coverage amount from the weather map");
	coverageAmountFirstSlider.SetSize(XMFLOAT2(wid, hei));
	coverageAmountFirstSlider.SetPos(XMFLOAT2(x, y += step));
	coverageAmountFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.coverageAmount; }));
	AddWidget(&coverageAmountFirstSlider);

	coverageMinimumFirstSlider.Create(0.0f, 1.0f, 0.0f, 1000.0f, "Coverage minimum 1: ");
	coverageMinimumFirstSlider.SetTooltip("Adjust the minimum amount from the weather map");
	coverageMinimumFirstSlider.SetSize(XMFLOAT2(wid, hei));
	coverageMinimumFirstSlider.SetPos(XMFLOAT2(x, y += step));
	coverageMinimumFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.coverageMinimum; }));
	AddWidget(&coverageMinimumFirstSlider);

	typeAmountFirstSlider.Create(0.0f, 10.0f, 1.0f, 1000.0f, "Type amount 1: ");
	typeAmountFirstSlider.SetTooltip("Adjust the type amount from the weather map");
	typeAmountFirstSlider.SetSize(XMFLOAT2(wid, hei));
	typeAmountFirstSlider.SetPos(XMFLOAT2(x, y += step));
	typeAmountFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.typeAmount; }));
	AddWidget(&typeAmountFirstSlider);

	typeMinimumFirstSlider.Create(0.0f, 1.0f, 0.0f, 1000.0f, "Type minimum 1: ");
	typeMinimumFirstSlider.SetTooltip("Adjust the minimum type from the weather map");
	typeMinimumFirstSlider.SetSize(XMFLOAT2(wid, hei));
	typeMinimumFirstSlider.SetPos(XMFLOAT2(x, y += step));
	typeMinimumFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.typeMinimum; }));
	AddWidget(&typeMinimumFirstSlider);

	rainAmountFirstSlider.Create(0.0f, 10.0f, 0.0f, 1000.0f, "Rain amount 1: ");
	rainAmountFirstSlider.SetTooltip("Adjust the rain amount from the weather map");
	rainAmountFirstSlider.SetSize(XMFLOAT2(wid, hei));
	rainAmountFirstSlider.SetPos(XMFLOAT2(x, y += step));
	rainAmountFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.rainAmount; }));
	AddWidget(&rainAmountFirstSlider);

	rainMinimumFirstSlider.Create(0.0f, 1.0f, 0.0f, 1000.0f, "Rain minimum 1: ");
	rainMinimumFirstSlider.SetTooltip("Adjust the minimum rain from the weather map");
	rainMinimumFirstSlider.SetSize(XMFLOAT2(wid, hei));
	rainMinimumFirstSlider.SetPos(XMFLOAT2(x, y += step));
	rainMinimumFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.rainMinimum; }));
	AddWidget(&rainMinimumFirstSlider);

	auto SetupTextFieldComponents4 = [&](wi::gui::TextInputField (&textFields)[4], std::string description, std::string tooltip)
	{
		for (size_t i = 0; i < 4; i++)
		{
			wi::gui::TextInputField& textField = textFields[i];
			textField.Create("");
			textField.SetTooltip(tooltip);
			textField.SetSize(XMFLOAT2(32.0f, hei));
			float posX = x + 32.0f * (float)i;
			if (i == 0)
			{
				textField.SetDescription(description);
				textField.SetPos(XMFLOAT2(posX, y += step));
			}
			else
			{
				textField.SetDescription("");
				textField.SetPos(XMFLOAT2(posX, y));
			}
			AddWidget(&textField);
		}
	};

	SetupTextFieldComponents4(gradientSmallFirstTextFields, "Gradient small: ", "Control with a gradient where small clouds should appear, based on type 0.0");
	gradientSmallFirstTextFields[0].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientSmall.x; }));
	gradientSmallFirstTextFields[1].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientSmall.y; }));
	gradientSmallFirstTextFields[2].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientSmall.z; }));
	gradientSmallFirstTextFields[3].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientSmall.w; }));

	SetupTextFieldComponents4(gradientMediumFirstTextFields, "Gradient medium: ", "Control with a gradient where medium clouds should appear, based on type 0.5");
	gradientMediumFirstTextFields[0].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientMedium.x; }));
	gradientMediumFirstTextFields[1].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientMedium.y; }));
	gradientMediumFirstTextFields[2].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientMedium.z; }));
	gradientMediumFirstTextFields[3].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientMedium.w; }));
	
	SetupTextFieldComponents4(gradientLargeFirstTextFields, "Gradient large: ", "Control with a gradient where large clouds should appear, based on type 1.0");
	gradientLargeFirstTextFields[0].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientLarge.x; }));
	gradientLargeFirstTextFields[1].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientLarge.y; }));
	gradientLargeFirstTextFields[2].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientLarge.z; }));
	gradientLargeFirstTextFields[3].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.gradientLarge.w; }));
	
	SetupTextFieldComponents4(anvilDeformationSmallFirstTextFields, "Anvil small: ", "Control the inward amount for small clouds (type 0.0). Specify amount top (X), top offset (Y), amount bot (Z), bot offset (W)");
	anvilDeformationSmallFirstTextFields[0].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationSmall.x; }));
	anvilDeformationSmallFirstTextFields[1].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationSmall.y; }));
	anvilDeformationSmallFirstTextFields[2].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationSmall.z; }));
	anvilDeformationSmallFirstTextFields[3].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationSmall.w; }));
	
	SetupTextFieldComponents4(anvilDeformationMediumFirstTextFields, "Anvil medium: ", "Control the inward amount for medium clouds (type 0.5). Specify amount top (X), top offset (Y), amount bot (Z), bot offset (W)");
	anvilDeformationMediumFirstTextFields[0].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationMedium.x; }));
	anvilDeformationMediumFirstTextFields[1].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationMedium.y; }));
	anvilDeformationMediumFirstTextFields[2].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationMedium.z; }));
	anvilDeformationMediumFirstTextFields[3].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationMedium.w; }));
		
	SetupTextFieldComponents4(anvilDeformationLargeFirstTextFields, "Anvil large: ", "Control the inward amount for large clouds (type 1.0). Specify amount top (X), top offset (Y), amount bot (Z), bot offset (W)");
	anvilDeformationLargeFirstTextFields[0].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationLarge.x; }));
	anvilDeformationLargeFirstTextFields[1].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationLarge.y; }));
	anvilDeformationLargeFirstTextFields[2].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationLarge.z; }));
	anvilDeformationLargeFirstTextFields[3].OnInputAccepted(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.anvilDeformationLarge.w; }));

	windSpeedFirstSlider.Create(0.0f, 50.0f, 15.0f, 1000.0f, "Wind speed 1: ");
	windSpeedFirstSlider.SetTooltip("Wind speed of the noise");
	windSpeedFirstSlider.SetSize(XMFLOAT2(wid, hei));
	windSpeedFirstSlider.SetPos(XMFLOAT2(x, y += step));
	windSpeedFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.windSpeed; }));
	AddWidget(&windSpeedFirstSlider);

	windAngleFirstSlider.Create(0.0f, XM_PI * 2.0f, 0.75f, 1000.0f, "Wind angle 1: ");
	windAngleFirstSlider.SetTooltip("Wind angle in radians");
	windAngleFirstSlider.SetSize(XMFLOAT2(wid, hei));
	windAngleFirstSlider.SetPos(XMFLOAT2(x, y += step));
	windAngleFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.windAngle; }));
	AddWidget(&windAngleFirstSlider);

	windUpAmountFirstSlider.Create(0.0f, 1.0f, 0.5f, 1000.0f, "Wind up amount 1: ");
	windUpAmountFirstSlider.SetTooltip("How much wind up drag the noise recieves");
	windUpAmountFirstSlider.SetSize(XMFLOAT2(wid, hei));
	windUpAmountFirstSlider.SetPos(XMFLOAT2(x, y += step));
	windUpAmountFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.windUpAmount; }));
	AddWidget(&windUpAmountFirstSlider);

	coverageWindSpeedFirstSlider.Create(0.0f, 50.0f, 30.0f, 1000.0f, "Coverage wind speed 1: ");
	coverageWindSpeedFirstSlider.SetSize(XMFLOAT2(wid, hei));
	coverageWindSpeedFirstSlider.SetPos(XMFLOAT2(x, y += step));
	coverageWindSpeedFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.coverageWindSpeed; }));
	AddWidget(&coverageWindSpeedFirstSlider);

	coverageWindAngleFirstSlider.Create(0.0f, XM_PI * 2.0f, 0.0f, 1000.0f, "Coverage wind angle 1: ");
	coverageWindAngleFirstSlider.SetTooltip("Wind angle in radians");
	coverageWindAngleFirstSlider.SetSize(XMFLOAT2(wid, hei));
	coverageWindAngleFirstSlider.SetPos(XMFLOAT2(x, y += step));
	coverageWindAngleFirstSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerFirst.coverageWindAngle; }));
	AddWidget(&coverageWindAngleFirstSlider);

	coverageAmountSecondSlider.Create(0.0f, 10.0f, 1.0f, 1000.0f, "Coverage amount 2: ");
	coverageAmountSecondSlider.SetTooltip("Adjust the coverage amount from the weather map");
	coverageAmountSecondSlider.SetSize(XMFLOAT2(wid, hei));
	coverageAmountSecondSlider.SetPos(XMFLOAT2(x, y += step));
	coverageAmountSecondSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerSecond.coverageAmount; }));
	AddWidget(&coverageAmountSecondSlider);

	coverageMinimumSecondSlider.Create(0.0f, 1.0f, 0.0f, 1000.0f, "Coverage minimum 2: ");
	coverageMinimumSecondSlider.SetTooltip("Adjust the minimum amount from the weather map");
	coverageMinimumSecondSlider.SetSize(XMFLOAT2(wid, hei));
	coverageMinimumSecondSlider.SetPos(XMFLOAT2(x, y += step));
	coverageMinimumSecondSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.volumetricCloudParameters.layerSecond.coverageMinimum; }));
	AddWidget(&coverageMinimumSecondSlider);

	auto bindMap = [this](wi::gui::Button& button, wi::Resource WeatherComponent::*resource,
		std::string WeatherComponent::*name, wi::resourcemanager::Flags flags = wi::resourcemanager::Flags::NONE) {
		button.OnClick([this, resource, name, flags](wi::gui::EventArgs) {
			if (!editor->GetCurrentScene().weathers.Contains(entity))
				return;
			auto assign = [this, resource, name, flags, tab = editor->GetCurrentEditorScene().id, id = entity](const std::string& path) {
				if (editor->session || editor->GetCurrentEditorScene().id != tab || entity != id)
					return;
				auto* target = editor->GetCurrentScene().weathers.GetComponent(id);
				if (!target)
					return;
				wi::Resource image;
				if (!path.empty())
				{
					image = wi::resourcemanager::Load(path, flags);
					if (!image.IsValid() || !image.GetTexture().IsValid())
						return;
				}
				WeatherState before{id, *target};
				target->*name = path;
				target->*resource = image;
				InvalidateProbes();
				pixelwolf::WorldGesture<WeatherState>{}.Commit(*editor, std::move(before), {id, *target}, WeatherState::Restore);
			};
			if ((GetWeather().*resource).IsValid())
			{
				assign({});
				return;
			}
			wi::helper::FileDialogParams params;
			params.type = wi::helper::FileDialogParams::OPEN;
			params.description = "Weather texture";
			params.extensions = wi::resourcemanager::GetSupportedImageExtensions();
			wi::helper::FileDialog(params, [assign](std::string path) {
				if (!path.empty())
					wi::eventhandler::Subscribe_Once(wi::eventhandler::EVENT_THREAD_SAFE_POINT, [assign, path](uint64_t) { assign(path); });
			});
		});
	};

	skyButton.Create("Load Sky");
	skyButton.SetTooltip("Load a skybox texture...\nIt can be either a cubemap or spherical projection map");
	skyButton.SetSize(XMFLOAT2(mod_wid, hei));
	skyButton.SetPos(XMFLOAT2(mod_x, y += step));
	bindMap(skyButton, &WeatherComponent::skyMap, &WeatherComponent::skyMapName);
	AddWidget(&skyButton);

	colorgradingButton.Create("Load Color Grading LUT");
	colorgradingButton.SetTooltip("Load a color grading lookup texture. It must be a 256x16 RGBA image!\nYou should use a lossless format for this such as PNG");
	colorgradingButton.SetSize(XMFLOAT2(mod_wid, hei));
	colorgradingButton.SetPos(XMFLOAT2(mod_x, y += step));
	bindMap(colorgradingButton, &WeatherComponent::colorGradingMap, &WeatherComponent::colorGradingMapName, wi::resourcemanager::Flags::IMPORT_COLORGRADINGLUT);
	AddWidget(&colorgradingButton);

	volumetricCloudsWeatherMapFirstButton.Create("Load Volumetric Clouds Weather Map 1");
	volumetricCloudsWeatherMapFirstButton.SetTooltip("Load a weather map for volumetric clouds. Red channel is coverage, green is type and blue is water density (rain).");
	volumetricCloudsWeatherMapFirstButton.SetSize(XMFLOAT2(mod_wid, hei));
	volumetricCloudsWeatherMapFirstButton.SetPos(XMFLOAT2(mod_x, y += step));
	bindMap(volumetricCloudsWeatherMapFirstButton, &WeatherComponent::volumetricCloudsWeatherMapFirst, &WeatherComponent::volumetricCloudsWeatherMapFirstName);
	AddWidget(&volumetricCloudsWeatherMapFirstButton);

	volumetricCloudsWeatherMapSecondButton.Create("Load Volumetric Clouds Weather Map 2");
	volumetricCloudsWeatherMapSecondButton.SetTooltip("Load a weather map for volumetric clouds. Red channel is coverage, green is type and blue is water density (rain).");
	volumetricCloudsWeatherMapSecondButton.SetSize(XMFLOAT2(mod_wid, hei));
	volumetricCloudsWeatherMapSecondButton.SetPos(XMFLOAT2(mod_x, y += step));
	bindMap(volumetricCloudsWeatherMapSecondButton, &WeatherComponent::volumetricCloudsWeatherMapSecond, &WeatherComponent::volumetricCloudsWeatherMapSecondName);
	AddWidget(&volumetricCloudsWeatherMapSecondButton);



	// Ocean params:
	ocean_enabledCheckBox.Create("Ocean simulation: ");
	ocean_enabledCheckBox.SetSize(XMFLOAT2(hei, hei));
	ocean_enabledCheckBox.SetPos(XMFLOAT2(x, y += step));
	ocean_enabledCheckBox.OnClick(WeatherAction(*this, [this](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.SetOceanEnabled(args.bValue);
		if (!weather.IsOceanEnabled())
		{
			editor->GetCurrentScene().ocean = {};
		}
		}));
	AddWidget(&ocean_enabledCheckBox);


	ocean_patchSizeSlider.Create(1, 1000, 1000, 100000, "Patch size: ");
	ocean_patchSizeSlider.SetSize(XMFLOAT2(wid, hei));
	ocean_patchSizeSlider.SetPos(XMFLOAT2(x, y += step));
	ocean_patchSizeSlider.SetValue(editor->GetCurrentScene().weather.oceanParameters.patch_length);
	ocean_patchSizeSlider.SetTooltip("Adjust water tiling patch size");
	ocean_patchSizeSlider.OnSlide(WeatherScalar<ScalarMode::RebuildOcean>(*this, [](WeatherComponent& w) -> auto& { return w.oceanParameters.patch_length; }));
	AddWidget(&ocean_patchSizeSlider);

	ocean_waveAmplitudeSlider.Create(0, 1000, 1000, 100000, "Wave amplitude: ");
	ocean_waveAmplitudeSlider.SetSize(XMFLOAT2(wid, hei));
	ocean_waveAmplitudeSlider.SetPos(XMFLOAT2(x, y += step));
	ocean_waveAmplitudeSlider.SetValue(editor->GetCurrentScene().weather.oceanParameters.wave_amplitude);
	ocean_waveAmplitudeSlider.SetTooltip("Adjust wave size");
	ocean_waveAmplitudeSlider.OnSlide(WeatherScalar<ScalarMode::RebuildOcean>(*this, [](WeatherComponent& w) -> auto& { return w.oceanParameters.wave_amplitude; }));
	AddWidget(&ocean_waveAmplitudeSlider);

	ocean_choppyScaleSlider.Create(0, 10, 1000, 100000, "Choppiness: ");
	ocean_choppyScaleSlider.SetSize(XMFLOAT2(wid, hei));
	ocean_choppyScaleSlider.SetPos(XMFLOAT2(x, y += step));
	ocean_choppyScaleSlider.SetValue(editor->GetCurrentScene().weather.oceanParameters.choppy_scale);
	ocean_choppyScaleSlider.SetTooltip("Adjust wave choppiness");
	ocean_choppyScaleSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.oceanParameters.choppy_scale; }));
	AddWidget(&ocean_choppyScaleSlider);

	ocean_windDependencySlider.Create(0, 1, 1000, 100000, "Wind dependency: ");
	ocean_windDependencySlider.SetSize(XMFLOAT2(wid, hei));
	ocean_windDependencySlider.SetPos(XMFLOAT2(x, y += step));
	ocean_windDependencySlider.SetValue(editor->GetCurrentScene().weather.oceanParameters.wind_dependency);
	ocean_windDependencySlider.SetTooltip("Adjust wind contribution");
	ocean_windDependencySlider.OnSlide(WeatherScalar<ScalarMode::RebuildOcean>(*this, [](WeatherComponent& w) -> auto& { return w.oceanParameters.wind_dependency; }));
	AddWidget(&ocean_windDependencySlider);

	ocean_timeScaleSlider.Create(0, 4, 1000, 100000, "Time scale: ");
	ocean_timeScaleSlider.SetSize(XMFLOAT2(wid, hei));
	ocean_timeScaleSlider.SetPos(XMFLOAT2(x, y += step));
	ocean_timeScaleSlider.SetValue(editor->GetCurrentScene().weather.oceanParameters.time_scale);
	ocean_timeScaleSlider.SetTooltip("Adjust simulation speed");
	ocean_timeScaleSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.oceanParameters.time_scale; }));
	AddWidget(&ocean_timeScaleSlider);

	ocean_heightSlider.Create(-100, 100, 0, 100000, "Water level: ");
	ocean_heightSlider.SetSize(XMFLOAT2(wid, hei));
	ocean_heightSlider.SetPos(XMFLOAT2(x, y += step));
	ocean_heightSlider.SetValue(0);
	ocean_heightSlider.SetTooltip("Adjust water level");
	ocean_heightSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.oceanParameters.waterHeight; }));
	AddWidget(&ocean_heightSlider);

	ocean_detailSlider.Create(1, 10, 0, 9, "Surface Detail: ");
	ocean_detailSlider.SetSize(XMFLOAT2(wid, hei));
	ocean_detailSlider.SetPos(XMFLOAT2(x, y += step));
	ocean_detailSlider.SetValue(4);
	ocean_detailSlider.SetTooltip("Adjust surface tessellation resolution. High values can decrease performance.");
	ocean_detailSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.oceanParameters.surfaceDetail; }));
	AddWidget(&ocean_detailSlider);

	ocean_toleranceSlider.Create(1, 10, 0, 1000, "Tolerance: ");
	ocean_toleranceSlider.SetSize(XMFLOAT2(wid, hei));
	ocean_toleranceSlider.SetPos(XMFLOAT2(x, y += step));
	ocean_toleranceSlider.SetValue(2);
	ocean_toleranceSlider.SetTooltip("Big waves can introduce glitches on screen borders, this can fix that but surface detail will decrease.");
	ocean_toleranceSlider.OnSlide(WeatherScalar(*this, [](WeatherComponent& w) -> auto& { return w.oceanParameters.surfaceDisplacementTolerance; }));
	AddWidget(&ocean_toleranceSlider);


	ocean_resetButton.Create("Reset Ocean");
	ocean_resetButton.SetTooltip("Reset ocean to default values.");
	ocean_resetButton.SetSize(XMFLOAT2(mod_wid, hei));
	ocean_resetButton.SetPos(XMFLOAT2(mod_x, y += step));
	ocean_resetButton.OnClick(WeatherAction(*this, [=](wi::gui::EventArgs args) {
		auto& weather = GetWeather();
		weather.oceanParameters = wi::Ocean::OceanParameters();
		editor->GetCurrentScene().ocean = {};
		}));
	AddWidget(&ocean_resetButton);


	preset0Button.Create("WeatherPreset - Default");
	preset0Button.SetTooltip("Apply this weather preset to the world.");
	preset0Button.SetSize(XMFLOAT2(mod_wid, hei));
	preset0Button.SetPos(XMFLOAT2(mod_x, y += step));
	preset0Button.OnClick(WeatherAction(*this, [=](wi::gui::EventArgs args) {

		auto& weather = GetWeather();
		weather = WeatherComponent();

		InvalidateProbes();

		}));
	AddWidget(&preset0Button);

	preset1Button.Create("WeatherPreset - Daytime");
	preset1Button.SetTooltip("Apply this weather preset to the world.");
	preset1Button.SetSize(XMFLOAT2(mod_wid, hei));
	preset1Button.SetPos(XMFLOAT2(mod_x, y += step));
	preset1Button.OnClick(WeatherAction(*this, [=](wi::gui::EventArgs args) {

		auto& weather = GetWeather();
		weather.ambient = XMFLOAT3(33.0f / 255.0f, 47.0f / 255.0f, 127.0f / 255.0f);
		weather.horizon = XMFLOAT3(101.0f / 255.0f, 101.0f / 255.0f, 227.0f / 255.0f);
		weather.zenith = XMFLOAT3(99.0f / 255.0f, 133.0f / 255.0f, 255.0f / 255.0f);
		weather.fogStart = 100;
		weather.fogDensity = 0.0025f;

		InvalidateProbes();

		}));
	AddWidget(&preset1Button);

	preset2Button.Create("WeatherPreset - Sunset");
	preset2Button.SetTooltip("Apply this weather preset to the world.");
	preset2Button.SetSize(XMFLOAT2(mod_wid, hei));
	preset2Button.SetPos(XMFLOAT2(mod_x, y += step));
	preset2Button.OnClick(WeatherAction(*this, [=](wi::gui::EventArgs args) {

		auto& weather = GetWeather();
		weather.ambient = XMFLOAT3(86.0f / 255.0f, 29.0f / 255.0f, 29.0f / 255.0f);
		weather.horizon = XMFLOAT3(121.0f / 255.0f, 28.0f / 255.0f, 22.0f / 255.0f);
		weather.zenith = XMFLOAT3(80.0f / 255.0f, 10.0f / 255.0f, 10.0f / 255.0f);
		weather.fogStart = 50;
		weather.fogDensity = 0.005f;

		InvalidateProbes();

		}));
	AddWidget(&preset2Button);

	preset3Button.Create("WeatherPreset - Cloudy");
	preset3Button.SetTooltip("Apply this weather preset to the world.");
	preset3Button.SetSize(XMFLOAT2(mod_wid, hei));
	preset3Button.SetPos(XMFLOAT2(mod_x, y += step));
	preset3Button.OnClick(WeatherAction(*this, [=](wi::gui::EventArgs args) {

		auto& weather = GetWeather();
		weather.ambient = XMFLOAT3(0.1f, 0.1f, 0.1f);
		weather.horizon = XMFLOAT3(0.38f, 0.38f, 0.38f);
		weather.zenith = XMFLOAT3(0.42f, 0.42f, 0.42f);
		weather.fogStart = 0;
		weather.fogDensity = 0.01f;

		InvalidateProbes();

		}));
	AddWidget(&preset3Button);

	preset4Button.Create("WeatherPreset - Night");
	preset4Button.SetTooltip("Apply this weather preset to the world.");
	preset4Button.SetSize(XMFLOAT2(mod_wid, hei));
	preset4Button.SetPos(XMFLOAT2(mod_x, y += step));
	preset4Button.OnClick(WeatherAction(*this, [=](wi::gui::EventArgs args) {

		auto& weather = GetWeather();
		weather.ambient = XMFLOAT3(12.0f / 255.0f, 21.0f / 255.0f, 77.0f / 255.0f);
		weather.horizon = XMFLOAT3(2.0f / 255.0f, 10.0f / 255.0f, 20.0f / 255.0f);
		weather.zenith = XMFLOAT3(0, 0, 0);
		weather.fogStart = 10;
		weather.fogDensity = 0.025f;

		InvalidateProbes();

		}));
	AddWidget(&preset4Button);

	preset5Button.Create("WeatherPreset - White Furnace");
	preset5Button.SetTooltip("The white furnace mode sets the environment to fully white, it is useful to test energy conservation of light and materials. \nIf you don't see it as fully white, it is because the tone mapping.");
	preset5Button.SetSize(XMFLOAT2(mod_wid, hei));
	preset5Button.SetPos(XMFLOAT2(mod_x, y += step));
	preset5Button.OnClick(WeatherAction(*this, [=](wi::gui::EventArgs args) {

		auto& weather = GetWeather();
		weather.ambient = XMFLOAT3(0, 0, 0);
		weather.horizon = XMFLOAT3(1, 1, 1);
		weather.zenith = XMFLOAT3(1, 1, 1);
		weather.fogStart = 0;
		weather.fogDensity = 0;

		InvalidateProbes();

		}));
	AddWidget(&preset5Button);




	SetMinimized(true);
	SetVisible(false);
}

void WeatherWindow::SetEntity(wi::ecs::Entity entity)
{
	this->entity = entity;
	Scene& scene = editor->GetCurrentScene();
	if (!scene.weathers.Contains(entity))
	{
		this->entity = INVALID_ENTITY;
	}
}

void WeatherWindow::UpdateData()
{
	if (editor == nullptr)
		return;
	Scene& scene = editor->GetCurrentScene();
	if (scene.weathers.GetCount() > 0)
	{
		auto& weather = GetWeather();

		if (!weather.skyMapName.empty())
		{
			skyButton.SetText(wi::helper::GetFileNameFromPath(weather.skyMapName));
		}

		if (!weather.colorGradingMapName.empty())
		{
			colorgradingButton.SetText(wi::helper::GetFileNameFromPath(weather.colorGradingMapName));
		}

		if (!weather.volumetricCloudsWeatherMapFirstName.empty())
		{
			volumetricCloudsWeatherMapFirstButton.SetText(wi::helper::GetFileNameFromPath(weather.volumetricCloudsWeatherMapFirstName));
		}

		if (!weather.volumetricCloudsWeatherMapSecondName.empty())
		{
			volumetricCloudsWeatherMapSecondButton.SetText(wi::helper::GetFileNameFromPath(weather.volumetricCloudsWeatherMapSecondName));
		}

		overrideFogColorCheckBox.SetCheck(weather.IsOverrideFogColor());
		heightFogCheckBox.SetCheck(weather.IsHeightFog());
		fogStartSlider.SetValue(weather.fogStart);
		fogDensitySlider.SetValue(weather.fogDensity);
		fogHeightStartSlider.SetValue(weather.fogHeightStart);
		fogHeightEndSlider.SetValue(weather.fogHeightEnd);
		gravitySlider.SetValue(weather.gravity.y);
		windSpeedSlider.SetValue(weather.windSpeed);
		windWaveSizeSlider.SetValue(weather.windWaveSize);
		windRandomnessSlider.SetValue(weather.windRandomness);
		skyExposureSlider.SetValue(weather.skyExposure);
		starsSlider.SetValue(weather.stars);
		skyRotationSlider.SetValue(wi::math::RadiansToDegrees(weather.sky_rotation));
		rainAmountSlider.SetValue(weather.rain_amount);
		rainLengthSlider.SetValue(weather.rain_length);
		rainSpeedSlider.SetValue(weather.rain_speed);
		rainScaleSlider.SetValue(weather.rain_scale);
		rainSplashScaleSlider.SetValue(weather.rain_splash_scale);
		windMagnitudeSlider.SetValue(XMVectorGetX(XMVector3Length(XMLoadFloat3(&weather.windDirection))));
		if (weather.windDirection.x != 0 || weather.windDirection.z != 0)
		{
			float turns = std::atan2(-weather.windDirection.z, weather.windDirection.x) / XM_2PI;
			windDirectionSlider.SetValue(turns < 0 ? turns + 1 : turns);
		}

		switch (colorComboBox.GetSelected())
		{
		default:
		case 0:
			colorPicker.SetPickColor(wi::Color::fromFloat3(weather.ambient));
			break;
		case 1:
			colorPicker.SetPickColor(wi::Color::fromFloat3(weather.horizon));
			break;
		case 2:
			colorPicker.SetPickColor(wi::Color::fromFloat3(weather.zenith));
			break;
		case 3:
			colorPicker.SetPickColor(wi::Color::fromFloat4(weather.oceanParameters.waterColor));
			break;
		case 4:
			colorPicker.SetPickColor(wi::Color::fromFloat4(weather.oceanParameters.extinctionColor));
			break;
		case 5:
			colorPicker.SetPickColor(wi::Color::fromFloat3(weather.volumetricCloudParameters.layerFirst.albedo));
			break;
		case 6:
			colorPicker.SetPickColor(wi::Color::fromFloat3(weather.volumetricCloudParameters.layerSecond.albedo));
			break;
		case 7:
			colorPicker.SetPickColor(wi::Color::fromFloat3(weather.volumetricCloudParameters.layerFirst.extinctionCoefficient));
			break;
		case 8:
			colorPicker.SetPickColor(wi::Color::fromFloat3(weather.volumetricCloudParameters.layerSecond.extinctionCoefficient));
			break;
		case 9:
			colorPicker.SetPickColor(wi::Color::fromFloat4(weather.rain_color));
			break;
		}

		realisticskyCheckBox.SetCheck(weather.IsRealisticSky());
		aerialperspectiveCheckBox.SetCheck(weather.IsRealisticSkyAerialPerspective());
		realisticskyHighQualityCheckBox.SetCheck(weather.IsRealisticSkyHighQuality());
		realisticskyReceiveShadowCheckBox.SetCheck(weather.IsRealisticSkyReceiveShadow());

		ocean_enabledCheckBox.SetCheck(weather.IsOceanEnabled());
		ocean_patchSizeSlider.SetValue(weather.oceanParameters.patch_length);
		ocean_waveAmplitudeSlider.SetValue(weather.oceanParameters.wave_amplitude);
		ocean_choppyScaleSlider.SetValue(weather.oceanParameters.choppy_scale);
		ocean_windDependencySlider.SetValue(weather.oceanParameters.wind_dependency);
		ocean_timeScaleSlider.SetValue(weather.oceanParameters.time_scale);
		ocean_heightSlider.SetValue(weather.oceanParameters.waterHeight);
		ocean_detailSlider.SetValue((float)weather.oceanParameters.surfaceDetail);
		ocean_toleranceSlider.SetValue(weather.oceanParameters.surfaceDisplacementTolerance);

		volumetricCloudsCheckBox.SetCheck(weather.IsVolumetricClouds());
		volumetricCloudsReceiveShadowCheckBox.SetCheck(weather.IsVolumetricCloudsReceiveShadow());
		volumetricCloudsCastShadowCheckBox.SetCheck(weather.IsVolumetricCloudsCastShadow());
		cloudStartHeightSlider.SetValue(weather.volumetricCloudParameters.cloudStartHeight);
		cloudThicknessSlider.SetValue(weather.volumetricCloudParameters.cloudThickness);
		skewAlongWindDirectionFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.skewAlongWindDirection);
		totalNoiseScaleFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.totalNoiseScale);
		curlScaleFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.curlScale);
		curlNoiseHeightFractionFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.curlNoiseHeightFraction);
		curlNoiseModifierFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.curlNoiseModifier);
		detailScaleFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.detailScale);
		detailNoiseHeightFractionFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.detailNoiseHeightFraction);
		detailNoiseModifierFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.detailNoiseModifier);
		skewAlongCoverageWindDirectionFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.skewAlongCoverageWindDirection);
		weatherScaleFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.weatherScale);
		coverageAmountFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.coverageAmount);
		coverageMinimumFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.coverageMinimum);
		typeAmountFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.typeAmount);
		typeMinimumFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.typeMinimum);
		rainAmountFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.rainAmount);
		rainMinimumFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.rainMinimum);
		gradientSmallFirstTextFields[0].SetValue(weather.volumetricCloudParameters.layerFirst.gradientSmall.x);
		gradientSmallFirstTextFields[1].SetValue(weather.volumetricCloudParameters.layerFirst.gradientSmall.y);
		gradientSmallFirstTextFields[2].SetValue(weather.volumetricCloudParameters.layerFirst.gradientSmall.z);
		gradientSmallFirstTextFields[3].SetValue(weather.volumetricCloudParameters.layerFirst.gradientSmall.w);
		gradientMediumFirstTextFields[0].SetValue(weather.volumetricCloudParameters.layerFirst.gradientMedium.x);
		gradientMediumFirstTextFields[1].SetValue(weather.volumetricCloudParameters.layerFirst.gradientMedium.y);
		gradientMediumFirstTextFields[2].SetValue(weather.volumetricCloudParameters.layerFirst.gradientMedium.z);
		gradientMediumFirstTextFields[3].SetValue(weather.volumetricCloudParameters.layerFirst.gradientMedium.w);
		gradientLargeFirstTextFields[0].SetValue(weather.volumetricCloudParameters.layerFirst.gradientLarge.x);
		gradientLargeFirstTextFields[1].SetValue(weather.volumetricCloudParameters.layerFirst.gradientLarge.y);
		gradientLargeFirstTextFields[2].SetValue(weather.volumetricCloudParameters.layerFirst.gradientLarge.z);
		gradientLargeFirstTextFields[3].SetValue(weather.volumetricCloudParameters.layerFirst.gradientLarge.w);
		anvilDeformationSmallFirstTextFields[0].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationSmall.x);
		anvilDeformationSmallFirstTextFields[1].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationSmall.y);
		anvilDeformationSmallFirstTextFields[2].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationSmall.z);
		anvilDeformationSmallFirstTextFields[3].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationSmall.w);
		anvilDeformationMediumFirstTextFields[0].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationMedium.x);
		anvilDeformationMediumFirstTextFields[1].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationMedium.y);
		anvilDeformationMediumFirstTextFields[2].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationMedium.z);
		anvilDeformationMediumFirstTextFields[3].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationMedium.w);
		anvilDeformationLargeFirstTextFields[0].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationLarge.x);
		anvilDeformationLargeFirstTextFields[1].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationLarge.y);
		anvilDeformationLargeFirstTextFields[2].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationLarge.z);
		anvilDeformationLargeFirstTextFields[3].SetValue(weather.volumetricCloudParameters.layerFirst.anvilDeformationLarge.w);
		windSpeedFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.windSpeed);
		windAngleFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.windAngle);
		windUpAmountFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.windUpAmount);
		coverageWindSpeedFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.coverageWindSpeed);
		coverageWindAngleFirstSlider.SetValue(weather.volumetricCloudParameters.layerFirst.coverageWindAngle);
		coverageAmountSecondSlider.SetValue(weather.volumetricCloudParameters.layerSecond.coverageAmount);
		coverageMinimumSecondSlider.SetValue(weather.volumetricCloudParameters.layerSecond.coverageMinimum);

		if (weather.skyMap.IsValid())
		{
			skyButton.SetText(wi::helper::GetFileNameFromPath(weather.skyMapName));
		}
		else
		{
			skyButton.SetText("Load Sky");
		}

		if (weather.colorGradingMap.IsValid())
		{
			colorgradingButton.SetText(wi::helper::GetFileNameFromPath(weather.colorGradingMapName));
		}
		else
		{
			colorgradingButton.SetText("Load Color Grading LUT");
		}

		if (weather.volumetricCloudsWeatherMapFirst.IsValid())
		{
			volumetricCloudsWeatherMapFirstButton.SetText(wi::helper::GetFileNameFromPath(weather.volumetricCloudsWeatherMapFirstName));
		}
		else
		{
			volumetricCloudsWeatherMapFirstButton.SetText("Load Volumetric Clouds Weather Map 1");
		}

		if (weather.volumetricCloudsWeatherMapSecond.IsValid())
		{
			volumetricCloudsWeatherMapSecondButton.SetText(wi::helper::GetFileNameFromPath(weather.volumetricCloudsWeatherMapSecondName));
		}
		else
		{
			volumetricCloudsWeatherMapSecondButton.SetText("Load Volumetric Clouds Weather Map 2");
		}
	}
	else
	{
		scene.weather = {};
		scene.weather.ambient = XMFLOAT3(0.9f, 0.9f, 0.9f);
		scene.weather.zenith = default_sky_zenith;
		scene.weather.horizon = default_sky_horizon;
		scene.weather.fogStart = std::numeric_limits<float>::max();
		scene.weather.fogDensity = 0;
	}
}

WeatherComponent& WeatherWindow::GetWeather() const
{
	Scene& scene = editor->GetCurrentScene();
	if (!scene.weathers.Contains(entity))
	{
		return scene.weather;
	}
	return *scene.weathers.GetComponent(entity);
}

void WeatherWindow::InvalidateProbes() const
{
	Scene& scene = editor->GetCurrentScene();

	// Also, we invalidate all environment probes to reflect the sky changes.
	for (size_t i = 0; i < scene.probes.GetCount(); ++i)
	{
		scene.probes[i].SetDirty();
	}
}

void WeatherWindow::UpdateWind()
{
	XMMATRIX rot = XMMatrixRotationY(windDirectionSlider.GetValue() * XM_PI * 2);
	XMVECTOR dir = XMVectorSet(1, 0, 0, 0);
	dir = XMVector3TransformNormal(dir, rot);
	dir *= windMagnitudeSlider.GetValue();
	XMStoreFloat3(&GetWeather().windDirection, dir);
}

void WeatherWindow::ResizeLayout()
{
	wi::gui::Window::ResizeLayout();
	layout.margin_left = 150;

	layout.add_fullwidth(primaryButton);
	layout.add_right(realisticskyCheckBox);
	layout.add_right(aerialperspectiveCheckBox);
	layout.add_right(realisticskyHighQualityCheckBox);
	layout.add_right(realisticskyReceiveShadowCheckBox);
	layout.add(colorComboBox);
	layout.add_fullwidth(colorPicker);
	layout.add_fullwidth(skyButton);
	layout.add_fullwidth(colorgradingButton);
	layout.add_right(heightFogCheckBox);
	overrideFogColorCheckBox.SetPos(XMFLOAT2(heightFogCheckBox.GetPos().x - 100, heightFogCheckBox.GetPos().y));
	layout.add(fogStartSlider);
	layout.add(fogDensitySlider);
	layout.add(fogHeightStartSlider);
	layout.add(fogHeightEndSlider);
	layout.add(gravitySlider);
	layout.add(windSpeedSlider);
	layout.add(windMagnitudeSlider);
	layout.add(windDirectionSlider);
	layout.add(windWaveSizeSlider);
	layout.add(windRandomnessSlider);
	layout.add(skyExposureSlider);
	layout.add(starsSlider);
	layout.add(skyRotationSlider);
	layout.add(rainAmountSlider);
	layout.add(rainLengthSlider);
	layout.add(rainSpeedSlider);
	layout.add(rainScaleSlider);
	layout.add(rainSplashScaleSlider);

	layout.jump();

	layout.add_right(volumetricCloudsCheckBox);
	layout.add_right(volumetricCloudsReceiveShadowCheckBox);
	layout.add_right(volumetricCloudsCastShadowCheckBox);
	layout.add(cloudStartHeightSlider);
	layout.add(cloudThicknessSlider);
	layout.add(skewAlongWindDirectionFirstSlider);
	layout.add(totalNoiseScaleFirstSlider);
	layout.add(curlScaleFirstSlider);
	layout.add(curlNoiseHeightFractionFirstSlider);
	layout.add(curlNoiseModifierFirstSlider);
	layout.add(detailScaleFirstSlider);
	layout.add(detailNoiseHeightFractionFirstSlider);
	layout.add(detailNoiseModifierFirstSlider);
	layout.add(skewAlongCoverageWindDirectionFirstSlider);
	layout.add(weatherScaleFirstSlider);
	layout.add(coverageAmountFirstSlider);
	layout.add(coverageMinimumFirstSlider);
	layout.add(typeAmountFirstSlider);
	layout.add(typeMinimumFirstSlider);
	layout.add(rainAmountFirstSlider);
	layout.add(rainMinimumFirstSlider);

	auto add_textfields4 = [&](wi::gui::TextInputField (&textFields)[4]) {
		layout.add_right(textFields[3]);
		textFields[2].SetPos(XMFLOAT2(textFields[3].GetPos().x - textFields[2].GetSize().x - layout.padding, textFields[3].GetPos().y));
		textFields[1].SetPos(XMFLOAT2(textFields[2].GetPos().x - textFields[1].GetSize().x - layout.padding, textFields[2].GetPos().y));
		textFields[0].SetPos(XMFLOAT2(textFields[1].GetPos().x - textFields[0].GetSize().x - layout.padding, textFields[1].GetPos().y));
	};

	add_textfields4(gradientSmallFirstTextFields);
	add_textfields4(gradientMediumFirstTextFields);
	add_textfields4(gradientLargeFirstTextFields);
	add_textfields4(anvilDeformationSmallFirstTextFields);
	add_textfields4(anvilDeformationMediumFirstTextFields);
	add_textfields4(anvilDeformationLargeFirstTextFields);

	layout.add(windSpeedFirstSlider);
	layout.add(windAngleFirstSlider);
	layout.add(windUpAmountFirstSlider);
	layout.add(coverageWindSpeedFirstSlider);
	layout.add(coverageWindAngleFirstSlider);
	layout.add(coverageAmountSecondSlider);
	layout.add(coverageMinimumSecondSlider);
	layout.add_fullwidth(volumetricCloudsWeatherMapFirstButton);
	layout.add_fullwidth(volumetricCloudsWeatherMapSecondButton);

	layout.jump();

	layout.add_right(ocean_enabledCheckBox);
	layout.add(ocean_patchSizeSlider);
	layout.add(ocean_waveAmplitudeSlider);
	layout.add(ocean_choppyScaleSlider);
	layout.add(ocean_windDependencySlider);
	layout.add(ocean_timeScaleSlider);
	layout.add(ocean_heightSlider);
	layout.add(ocean_detailSlider);
	layout.add(ocean_toleranceSlider);
	layout.add_fullwidth(ocean_resetButton);

	layout.jump();

	layout.add_fullwidth(preset0Button);
	layout.add_fullwidth(preset1Button);
	layout.add_fullwidth(preset2Button);
	layout.add_fullwidth(preset3Button);
	layout.add_fullwidth(preset4Button);
	layout.add_fullwidth(preset5Button);

}
