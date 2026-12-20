#include"Scene/GameRulePanel.h"
#include"Scene/GameRule.h"
#include"GameObject/Player.h"
#include"System/imgui/imgui.h"

namespace Scenes
{
	void SetFrontBlockedFromRule(GameObjects::Player& _player, const GameRule& _rule)
	{
		GameObjects::Player::FrontBlockedParams& params = _player.GetFrontBlockedParams();
		params.isEnabled = _rule.isFrontBlockedDeath;
		params.distance = _rule.frontBlockedDistance;
		params.radius = _rule.frontBlockedRadius;
		params.deathTime = _rule.frontBlockedTime;
		params.maxSpeed = _rule.frontBlockedMaxSpeed;
	}

	void ApplyGameRuleToPlayer(GameObjects::Player& _player)
	{
		GameRule rule;
		rule.Load(GameRule::DEFAULT_PATH);
		_player.SetDeathHitSpeed(rule.deathHitSpeed);
		_player.SetDriftEndStopDuration(rule.driftEndStopDuration);
		_player.SetWallDeathFrontOnly(rule.isWallDeathFrontOnly);
		_player.SetWallHeadOnAngleDeg(rule.wallHeadOnAngle);
		SetFrontBlockedFromRule(_player, rule);
	}

	void DrawGameRulePanel(GameObjects::Player& _player)
	{
		ImGui::SetNextWindowPos(ImVec2(940.0f, 420.0f), ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Game Rule", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			float speed = _player.GetDeathHitSpeed();
			ImGui::PushItemWidth(150.0f);
			if (ImGui::SliderFloat("Death hit speed", &speed, 0.0f, 300.0f, "%.0f"))
			{
				_player.SetDeathHitSpeed(speed);
			}
			float driftEndStop = _player.GetDriftEndStopDuration();
			if (ImGui::SliderFloat("Drift end stop (s)", &driftEndStop, 0.0f, 2.0f, "%.2f"))
			{
				_player.SetDriftEndStopDuration(driftEndStop);
			}

			//	壁に当たったときの死亡の条件(正面だけ死亡にすると、横・斜めに当たっても生き残る)
			bool frontOnly = _player.IsWallDeathFrontOnly();
			if (ImGui::Checkbox("Wall death: front hit only", &frontOnly))
			{
				_player.SetWallDeathFrontOnly(frontOnly);
			}
			float headOnAngle = _player.GetWallHeadOnAngleDeg();
			if (ImGui::SliderFloat("Front hit angle (deg)", &headOnAngle, 0.0f, 89.0f, "%.0f"))
			{
				_player.SetWallHeadOnAngleDeg(headOnAngle);
			}

			//	前が壁に塞がれて進めないときの死亡(センサーは、車の前に置いた小さな球)
			GameObjects::Player::FrontBlockedParams& blocked = _player.GetFrontBlockedParams();
			ImGui::Checkbox("Blocked ahead: death", &blocked.isEnabled);
			ImGui::SliderFloat("Sensor distance", &blocked.distance, 2.0f, 40.0f, "%.1f");
			ImGui::SliderFloat("Sensor radius", &blocked.radius, 0.1f, 10.0f, "%.1f");
			ImGui::SliderFloat("Blocked time (s)", &blocked.deathTime, 0.0f, 2.0f, "%.2f");
			ImGui::SliderFloat("Blocked max speed", &blocked.maxSpeed, 0.0f, 300.0f, "%.0f");
			ImGui::PopItemWidth();
			ImGui::Text("Blocked for: %.2f s", _player.GetFrontBlockedTimer());
			ImGui::Text("Current speed: %.0f", _player.GetMoveSpeed());

			//	ほかのルールの値は、ファイルの内容のまま残す
			if (ImGui::Button("Save"))
			{
				GameRule rule;
				rule.Load(GameRule::DEFAULT_PATH);
				rule.deathHitSpeed = speed;
				rule.driftEndStopDuration = driftEndStop;
				rule.isWallDeathFrontOnly = frontOnly;
				rule.wallHeadOnAngle = headOnAngle;
				rule.isFrontBlockedDeath = blocked.isEnabled;
				rule.frontBlockedDistance = blocked.distance;
				rule.frontBlockedRadius = blocked.radius;
				rule.frontBlockedTime = blocked.deathTime;
				rule.frontBlockedMaxSpeed = blocked.maxSpeed;
				rule.Save(GameRule::DEFAULT_PATH);
			}
			ImGui::SameLine();
			if (ImGui::Button("Load"))
			{
				ApplyGameRuleToPlayer(_player);
			}
		}
		ImGui::End();
	}
}
