#include "stdafx.h"
#include "Pixelwolf.h"

namespace pixelwolf
{
	using namespace wi::scene;

	namespace
	{
		const Property enabled{ "Enabled", true };
		const Property speed{ "Speed (m/s)", 4.f, 0.f, 20.f };
		const Property sensitivity{ "Sensitivity", 0.0025f, 0.0001f, 0.05f };
		const Property height{ "Height (m)", 1.8f, 1.f, 3.f };

		struct Player final : Behaviour
		{
			Entity entity;
			float yaw, pitch = 0, moveSpeed, lookSpeed;

			Player(Scene& scene, Entity id, const Settings& config) : entity(id)
			{
				auto& transform = *scene.transforms.GetComponent(id);
				const auto forward = transform.GetForward();
				yaw = std::atan2(forward.x, forward.z);
				moveSpeed = std::get<float>(config.Read(speed));
				lookSpeed = std::get<float>(config.Read(sensitivity));
				auto position = transform.GetPosition();
				scene.Component_Detach(id);
				auto& character = scene.characters.Contains(id) ?
					*scene.characters.GetComponent(id) : scene.characters.Create(id);
				character.SetPosition(position);
				character.SetActive(true);
				character.SetFootPlacementEnabled(false);
				character.height = std::get<float>(config.Read(height));
				character.width = 0.32f;
				character.ground_friction = 1;
			}

			void Update(Scene& scene, CameraComponent& camera, float) override
			{
				using namespace wi::input;
				auto character = scene.characters.GetComponent(entity);
				if (!character)
					return;
				const auto delta = GetMouseState().delta_position;
				yaw += delta.x * lookSpeed;
				pitch = std::clamp(pitch + delta.y * lookSpeed, -1.55f, 1.55f);
				const float x = float(Down(BUTTON('D'))) - float(Down(BUTTON('A')));
				const float z = float(Down(BUTTON('W'))) - float(Down(BUTTON('S')));
				const float scale = moveSpeed / std::max(1.f, std::sqrt(x*x + z*z));
				const float s = std::sin(yaw), c = std::cos(yaw);
				// Leave vertical velocity and collision response to Wicked.
				character->velocity.x = (x*c + z*s) * scale;
				character->velocity.z = (z*c - x*s) * scale;
				character->facing_next = XMFLOAT3(s, 0, c);
				const auto pos = character->GetPositionInterpolated();
				camera.SetOrtho(false);
				camera.SetCustomProjectionEnabled(false);
				camera.TransformCamera(XMMatrixRotationRollPitchYaw(pitch, yaw, 0) *
					XMMatrixTranslation(pos.x, pos.y + character->height - 0.15f, pos.z));
				camera.UpdateCamera();
			}
		};

		std::unique_ptr<Behaviour> StartPlayer(Scene& scene, Entity id, const Settings& config)
		{
			if (!std::get<bool>(config.Read(enabled)) || !scene.transforms.Contains(id))
				return {};
			auto& players = FirstPerson().Components(scene);
			for (size_t i = 0; i < players.GetCount(); ++i)
			{
				if (players.GetEntity(i) == id)
					break;
				if (scene.transforms.Contains(players.GetEntity(i)) && std::get<bool>(players[i].Read(enabled)))
					return {}; // One local camera. The first enabled spawn wins.
			}
			return std::make_unique<Player>(scene, id, config);
		}
	}

	const Type& FirstPerson()
	{
		static const Type type{ "pixelwolf.FirstPerson", "First-person player",
			{ enabled, speed, sensitivity, height }, StartPlayer };
		return type;
	}
}
