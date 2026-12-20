#include"System/CameraTuning.h"
#include"System/LoadFile.h"
#include"System/StringConverter.h"
#include"System/imgui/imgui.h"
#include<algorithm>
#include<filesystem>
#include<vector>

namespace System
{
	namespace Debug
	{
		namespace
		{
			//	保存・読み込みで使う、項目名と値の対応表
			struct ParamEntry
			{
				const char* name;
				float* pValue;
			};

			//	スライダーの横に数値の入力欄を並べる(スライダーで大まかに、入力欄で実数値を直接指定できる)
			//	どちらで変えても範囲内に収める(追従率などは範囲外にすると動きが壊れるため)
			bool DebugSliderWithInput(const char* _label, float* _pValue, float _min, float _max)
			{
				ImGui::PushID(_label);

				ImGui::SetNextItemWidth(180.0f);
				bool changed = ImGui::SliderFloat("##slider", _pValue, _min, _max);

				ImGui::SameLine();
				ImGui::SetNextItemWidth(80.0f);
				changed |= ImGui::InputFloat("##input", _pValue, 0.0f, 0.0f, "%.3f");

				ImGui::SameLine();
				ImGui::TextUnformatted(_label);

				ImGui::PopID();

				if (changed)
				{
					*_pValue = (std::min)((std::max)(*_pValue, _min), _max);
				}
				return changed;
			}

			std::vector<ParamEntry> MakeEntries(CameraTuning::Params& _p)
			{
				return {
					{ "BackOffset", &_p.backOffset },
					{ "HeightOffset", &_p.heightOffset },
					{ "SideOffset", &_p.sideOffset },
					{ "LookatRight", &_p.lookatRight },
					{ "LookatUp", &_p.lookatUp },
					{ "LookatForward", &_p.lookatForward },
					{ "OffsetX", &_p.offset.x },
					{ "OffsetY", &_p.offset.y },
					{ "OffsetZ", &_p.offset.z },
					{ "Fov", &_p.fov },
					{ "FovSpeedAdd", &_p.fovSpeedAdd },
					{ "FovSmoothSpeed", &_p.fovSmoothSpeed },
					{ "FovKeepSize", &_p.fovKeepSize },
					{ "DofEnabled", &_p.dofEnabled },
					{ "DofAutoFocus", &_p.dofAutoFocus },
					{ "DofFocusDistance", &_p.dofFocusDistance },
					{ "DofFocusRange", &_p.dofFocusRange },
					{ "DofTransition", &_p.dofTransition },
					{ "DofMaxBlur", &_p.dofMaxBlur },
					{ "DofAreaMode", &_p.dofAreaMode },
					{ "DofAreaRight", &_p.dofAreaRight },
					{ "DofAreaUp", &_p.dofAreaUp },
					{ "DofAreaForward", &_p.dofAreaForward },
					{ "DofAreaRadius", &_p.dofAreaRadius },
					{ "DofAreaTransition", &_p.dofAreaTransition },
					{ "DistanceSmoothSpeed", &_p.distanceSmoothSpeed },
					{ "RotFollowNear", &_p.rotFollowNear },
					{ "RotFollowFar", &_p.rotFollowFar },
					{ "RotThreshold", &_p.rotThreshold },
					{ "GroupLookatEnabled", &_p.groupLookatEnabled },
					{ "GroupLookatOffOnRail", &_p.groupLookatOffOnRail },
					{ "GroupLookatRatio", &_p.groupLookatRatio },
					{ "GroupLookatSpeed", &_p.groupLookatSpeed },
					{ "RollScale", &_p.rollScale },
					{ "RollSmoothSpeed", &_p.rollSmoothSpeed },
					{ "CounterWeightSpeed", &_p.counterWeightSpeed },
					{ "KeepInFrameEnabled", &_p.keepInFrameEnabled },
					{ "KeepInFrameRatio", &_p.keepInFrameRatio },
					{ "CollisionEnabled", &_p.collisionEnabled },
					{ "PlayerCollisionRadius", &_p.playerCollisionRadius },
					{ "CameraCollisionRadius", &_p.cameraCollisionRadius },
					{ "CountermeasureMode", &_p.countermeasureMode },
					{ "TiltMaxDown", &_p.tiltMaxDown },
					{ "TiltMaxUp", &_p.tiltMaxUp },
					{ "VerticalTurnAngle", &_p.verticalTurnAngle },
					{ "VerticalTurnSpeed", &_p.verticalTurnSpeed },
					{ "PointTurnSpeed", &_p.pointTurnSpeed },
					{ "PointTurnBlendSpeed", &_p.pointTurnBlendSpeed },
				};
			}
		}

		CameraTuning& CameraTuning::GetInstance()
		{
			static CameraTuning instance;
			return instance;
		}

		void CameraTuning::Reset()
		{
			params = Params();
		}

		bool CameraTuning::Save(const std::string& _path) const
		{
			//	保存先のフォルダが無ければ作る
			std::filesystem::path parent = std::filesystem::path(_path).parent_path();
			if (!parent.empty())
			{
				std::error_code ec;
				std::filesystem::create_directories(parent, ec);
			}

			Params copy = params;

			FileLoad::CSVReader csv;
			csv.AddRow({ "Name", "Value" });
			for (auto& entry : MakeEntries(copy))
			{
				csv.AddRow({ entry.name, std::to_string(*entry.pValue) });
			}

			return csv.Save(_path);
		}

		bool CameraTuning::Load(const std::string& _path)
		{
			FileLoad::CSVReader csv;
			if (!csv.Load(_path))
			{
				return false;
			}

			std::vector<std::string> names = csv.GetColumn(0);
			std::vector<std::string> values = csv.GetColumn(1);

			//	1行目はヘッダなので飛ばす。名前が一致した項目だけ上書きする(古いファイルに無い項目は今の値のまま)
			for (auto& entry : MakeEntries(params))
			{
				for (size_t row = 1; row < names.size() && row < values.size(); row++)
				{
					if (names[row] == entry.name)
					{
						*entry.pValue = System::Convert::String::ToFloat(values[row]);
						break;
					}
				}
			}

			return true;
		}

		void CameraTuning::DebugDrawUI()
		{
			//	ONの間は、下の調整値の結果が画面にそのまま出る(自由視点の操作はできない)。速度は一番下のSpeed rateで指定する
			ImGui::Checkbox("View from follow camera", &lookThroughFollow);

			ImGui::Separator();
			ImGui::Text("Position (added to the speed curve)");
			DebugSliderWithInput("Back", &params.backOffset, -100.0f, 100.0f);
			DebugSliderWithInput("Height", &params.heightOffset, -50.0f, 50.0f);
			DebugSliderWithInput("Side", &params.sideOffset, -50.0f, 50.0f);

			ImGui::Separator();
			ImGui::Text("Lookat (offset from player)");
			DebugSliderWithInput("Right", &params.lookatRight, -50.0f, 50.0f);
			DebugSliderWithInput("Up", &params.lookatUp, -50.0f, 50.0f);
			DebugSliderWithInput("Forward", &params.lookatForward, -50.0f, 50.0f);

			ImGui::Separator();
			ImGui::Text("Offset (lookat, camera-relative. Y+ = player lower on screen)");
			DebugSliderWithInput("Offset X (right)", &params.offset.x, -50.0f, 50.0f);
			DebugSliderWithInput("Offset Y (up)", &params.offset.y, -50.0f, 50.0f);
			DebugSliderWithInput("Offset Z (forward)", &params.offset.z, -50.0f, 50.0f);

			ImGui::Separator();
			ImGui::Text("fov");
			DebugSliderWithInput("FOV", &params.fov, 20.0f, 120.0f);
			DebugSliderWithInput("FOV add at max speed", &params.fovSpeedAdd, 0.0f, 40.0f);
			DebugSliderWithInput("FOV smooth", &params.fovSmoothSpeed, 0.1f, 20.0f);
			{
				//	ONにすると、視野角を変えても注視点の見た目の大きさが変わらないよう、カメラの距離を変える(基準は45度)
				bool fovKeepSize = params.fovKeepSize >= 0.5f;
				if (ImGui::Checkbox("Adjust distance (CalcPositionForFov)", &fovKeepSize))
				{
					params.fovKeepSize = fovKeepSize ? 1.0f : 0.0f;
				}
			}

			ImGui::Separator();
			ImGui::Text("dof (depth of field)");
			{
				bool dofEnabled = params.dofEnabled >= 0.5f;
				if (ImGui::Checkbox("Depth of field", &dofEnabled))
				{
					params.dofEnabled = dofEnabled ? 1.0f : 0.0f;
				}
				bool dofAutoFocus = params.dofAutoFocus >= 0.5f;
				if (ImGui::Checkbox("Focus on player", &dofAutoFocus))
				{
					params.dofAutoFocus = dofAutoFocus ? 1.0f : 0.0f;
				}
			}
			DebugSliderWithInput("Focus distance", &params.dofFocusDistance, 1.0f, 1000.0f);
			DebugSliderWithInput("Focus range", &params.dofFocusRange, 0.0f, 500.0f);
			DebugSliderWithInput("Blur transition", &params.dofTransition, 1.0f, 1000.0f);
			DebugSliderWithInput("Max blur (px)", &params.dofMaxBlur, 0.0f, 20.0f);
			//	手前のぼけは赤、奥のぼけは青
			ImGui::Checkbox("Show focus area", &showDofFocus);

			//	車の周りだけをくっきりさせる方式(3D空間の距離でぼかす)
			ImGui::Text("Area around player");
			{
				int areaMode = static_cast<int>(params.dofAreaMode + 0.5f);
				bool areaChanged = false;
				areaChanged |= ImGui::RadioButton("Off##dofArea", &areaMode, 0);
				ImGui::SameLine();
				areaChanged |= ImGui::RadioButton("At camera point##dofArea", &areaMode, 1);
				ImGui::SameLine();
				areaChanged |= ImGui::RadioButton("Always##dofArea", &areaMode, 2);
				if (areaChanged)
				{
					params.dofAreaMode = static_cast<float>(areaMode);
				}
			}
			DebugSliderWithInput("Area right", &params.dofAreaRight, -100.0f, 100.0f);
			DebugSliderWithInput("Area up", &params.dofAreaUp, -50.0f, 50.0f);
			DebugSliderWithInput("Area forward", &params.dofAreaForward, -100.0f, 100.0f);
			DebugSliderWithInput("Area radius", &params.dofAreaRadius, 0.0f, 200.0f);
			DebugSliderWithInput("Area transition", &params.dofAreaTransition, 1.0f, 500.0f);

			ImGui::Separator();
			ImGui::Text("Follow speed");
			DebugSliderWithInput("Distance smooth", &params.distanceSmoothSpeed, 0.1f, 20.0f);
			DebugSliderWithInput("Rotation rate (near)", &params.rotFollowNear, 0.01f, 1.0f);
			DebugSliderWithInput("Rotation rate (far)", &params.rotFollowFar, 0.01f, 1.0f);
			DebugSliderWithInput("Rotation threshold", &params.rotThreshold, 0.05f, 1.5f);
			//	ON / OFF は、Debug Information の「Group Lookat」で切り替える(プレビューモードに入らなくても使える)
			DebugSliderWithInput("Group lookat ratio", &params.groupLookatRatio, 0.0f, 1.0f);
			DebugSliderWithInput("Group lookat speed", &params.groupLookatSpeed, 0.1f, 20.0f);

			ImGui::Separator();
			ImGui::Text("Roll");
			DebugSliderWithInput("Roll scale", &params.rollScale, 0.0f, 1.0f);
			DebugSliderWithInput("Roll smooth", &params.rollSmoothSpeed, 0.1f, 20.0f);
			DebugSliderWithInput("Counter weight", &params.counterWeightSpeed, 0.0f, 30.0f);

			ImGui::Separator();
			ImGui::Text("Keep player in frame");
			{
				//	プレイヤーが画面の範囲から出そうなとき、カメラの向きを直して範囲内に収める
				bool keepInFrameEnabled = params.keepInFrameEnabled >= 0.5f;
				if (ImGui::Checkbox("Keep player in frame", &keepInFrameEnabled))
				{
					params.keepInFrameEnabled = keepInFrameEnabled ? 1.0f : 0.0f;
				}
			}
			//	画面の中央から端までを1とした割合。1=画面の端まで許す、0=許さない(常に画面の中央)
			DebugSliderWithInput("Allowed range", &params.keepInFrameRatio, 0.0f, 1.0f);

			ImGui::Separator();
			ImGui::Text("Player / camera collision");
			{
				//	プレイヤーとカメラの球が重ならないよう、カメラを押し出す(近づきすぎを防ぐ)
				bool collisionEnabled = params.collisionEnabled >= 0.5f;
				if (ImGui::Checkbox("Camera collision", &collisionEnabled))
				{
					params.collisionEnabled = collisionEnabled ? 1.0f : 0.0f;
				}
			}
			DebugSliderWithInput("Player radius", &params.playerCollisionRadius, 0.0f, 50.0f);
			DebugSliderWithInput("Camera radius", &params.cameraCollisionRadius, 0.0f, 50.0f);

			ImGui::Separator();
			ImGui::Text("Motion sickness countermeasure");
			{
				//	どの対策を使うかをここで切り替える(0=なし, 1=案1, 2=案2)
				int mode = static_cast<int>(params.countermeasureMode + 0.5f);
				bool modeChanged = false;
				modeChanged |= ImGui::RadioButton("Off", &mode, 0);
				ImGui::SameLine();
				modeChanged |= ImGui::RadioButton("Plan 1: slow turn", &mode, 1);
				ImGui::SameLine();
				modeChanged |= ImGui::RadioButton("Plan 2: tilt limit", &mode, 2);
				if (modeChanged)
				{
					params.countermeasureMode = static_cast<float>(mode);
				}
			}

			ImGui::Separator();
			ImGui::Text("Plan 2: tilt limit");
			DebugSliderWithInput("Tilt max down", &params.tiltMaxDown, 10.0f, 90.0f);
			DebugSliderWithInput("Tilt max up", &params.tiltMaxUp, 10.0f, 90.0f);

			ImGui::Separator();
			ImGui::Text("Plan 1: looking straight down/up");
			DebugSliderWithInput("Slow-turn angle", &params.verticalTurnAngle, 5.0f, 80.0f);
			DebugSliderWithInput("Slow-turn speed", &params.verticalTurnSpeed, 0.1f, 20.0f);

			ImGui::Separator();
			ImGui::Text("Plan 1: inside a CameraPoint");
			DebugSliderWithInput("Point turn speed", &params.pointTurnSpeed, 0.1f, 20.0f);
			DebugSliderWithInput("Point turn blend", &params.pointTurnBlendSpeed, 0.5f, 20.0f);

			ImGui::Separator();
			ImGui::Text("Marker (preview only)");
			ImGui::Checkbox("Show follow camera", &showMarker);
			DebugSliderWithInput("Speed rate", &previewSpeedRate, 0.0f, 1.0f);

			ImGui::Separator();
			ImGui::Text("Save / Load");
			ImGui::InputText("File", m_fileNameBuf, sizeof(m_fileNameBuf));

			if (ImGui::Button("Save"))
			{
				m_message = Save(m_fileNameBuf) ? "Saved" : "Save failed";
			}
			ImGui::SameLine();
			if (ImGui::Button("Load"))
			{
				m_message = Load(m_fileNameBuf) ? "Loaded" : "Load failed (file not found)";
			}
			ImGui::SameLine();
			if (ImGui::Button("Reset"))
			{
				Reset();
				m_message = "Reset to default";
			}

			if (!m_message.empty())
			{
				ImGui::Text("%s", m_message.c_str());
			}
		}
	}
}
