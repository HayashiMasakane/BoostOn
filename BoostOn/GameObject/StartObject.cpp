#include "GameObject/StartObject.h"
#include "System/FPS.h"
#include "UIManager.h"
#include "UI/Image.h"
#include"System/CameraPositionManager.h"
#include <algorithm>

namespace GameObjects
{
	namespace
	{
		//	カウントダウン用のカメラ位置は、追従カメラ(0)や、カメラポイント(1)より優先する
		constexpr int START_CAMERA_PRIORITY = 10;

		//	読み込みで時間が飛んだときに、カウントダウンが一瞬で進まないようにする上限(秒)
		constexpr float MAX_STEP_DELTA = 0.1f;

		//	画像の見た目(画像は Asset/Texture/Start/ にある)
		constexpr const char* NUMBER_PATHS[StartObject::COUNT] = { "Asset/Texture/Start/Count3.png", "Asset/Texture/Start/Count2.png", "Asset/Texture/Start/Count1.png" };
		constexpr const char* START_PATH = "Asset/Texture/Start/Start.png";
		constexpr float NUMBER_WIDTH = 256.0f;
		constexpr float NUMBER_HEIGHT = 320.0f;
		constexpr float START_WIDTH = 800.0f;
		constexpr float START_HEIGHT = 256.0f;
		constexpr float LABEL_OFFSET_Y = -80.0f;		//	画面中央より少し上
		constexpr float POP_SCALE = 1.5f;				//	出た直後の拡大率
		constexpr float POP_SECONDS = 0.25f;			//	等倍に戻るまでの時間(秒)

		struct CameraSetting
		{
			Vector3 offset;		//	カメラの位置(右・上・後ろ。プレイヤーの向き基準)
			Vector3 look;		//	見る場所(同じ取り方)
			float blendTime;	//	このカメラへ切り替わる時間(秒)。最後のカメラは、追従カメラへ戻る時間にもなる
		};

		//	3: 車の前の斜め下から、車を見る
		//	2: 車の右の横から見る
		//	1: 車の後ろの少し高い所から、道の先を見る
		const CameraSetting SETTINGS[StartObject::COUNT] =
		{
			{ Vector3(-25.0f, 6.0f, -55.0f), Vector3(0.0f, 6.0f, 0.0f), 0.5f },
			{ Vector3(45.0f, 10.0f, -5.0f), Vector3(0.0f, 6.0f, 0.0f), 0.6f },
			{ Vector3(0.0f, 20.0f, 60.0f), Vector3(0.0f, 8.0f, -60.0f), 0.8f },
		};
	}

	StartObject::StartObject()
	{
		for (int i = 0; i < COUNT; ++i)
		{
			m_cameras[i].SetOffset(SETTINGS[i].offset);
			m_cameras[i].SetLook(SETTINGS[i].look);
			m_cameras[i].SetBlendTime(SETTINGS[i].blendTime);
			m_cameras[i].SetPriority(START_CAMERA_PRIORITY);
		}
		ApplyActiveCamera();
	}

	void StartObject::OnInit()
	{
		//	画像を出すUIを作る。表示は毎フレーム UpdateImage() で更新する
		System::UI::UIManager::GetInstance().AddUI<UIs::Image>(IMAGE_UI_NAME);
		UpdateImage();


	}

	void StartObject::OnUninit()
	{
		//	自分が出した画像を消す(Scene がこのオブジェクトを削除するときに呼ばれる)
		System::UI::UIManager::GetInstance().RemoveUI(IMAGE_UI_NAME);
	}

	void StartObject::OnUpdate(const std::uint64_t& _deltaTime)
	{
		if (!IsFinished())
		{
			m_elapsed += std::min(System::FPS::GetDeltaSeconds(), MAX_STEP_DELTA);
		}
		ApplyActiveCamera();
		SyncCameraSRT();
		UpdateImage();
	}

	void StartObject::OnDraw()
	{
		//	見えないオブジェクト(カメラ位置を持つだけ。画像は Image UI として UIManager が描く)
	}

	void StartObject::OnDebugDraw()
	{
		for (auto& camera : m_cameras)
		{
			camera.DebugDraw(true);
		}
	}

	void StartObject::GetDebugUIs()
	{
		SetDebugUI("Camera 3", [this]() { m_cameras[0].DebugDrawTuningUI(true); });
		SetDebugUI("Camera 2", [this]() { m_cameras[1].DebugDrawTuningUI(true); });
		SetDebugUI("Camera 1", [this]() { m_cameras[2].DebugDrawTuningUI(true); });
	}

	void StartObject::UpdateImage()
	{
		UIs::Image* pImage = System::UI::UIManager::GetInstance().GetUI<UIs::Image>(IMAGE_UI_NAME);
		if (pImage == nullptr)
		{
			return;
		}

		//	同じ画像なら、Image が読み直さない
		const Label label = GetLabel();
		pImage->SetTexture(label.texturePath);

		SRT srt = pImage->GetSRT();
		srt.pos = Vector3(0.0f, label.offsetY, 0.0f);
		srt.scale = Vector3(label.width * label.scale, label.height * label.scale, 1.0f);
		pImage->SetSRT(srt);
	}

	void StartObject::ApplyActiveCamera()
	{
		const bool isCounting = IsCounting();
		const int number = COUNT - std::min(static_cast<int>(m_elapsed / STEP_SECONDS), COUNT - 1);
		for (int i = 0; i < COUNT; ++i)
		{
			//	数えている間だけ、今の数(3のとき[0]、2のとき[1]、1のとき[2])を有効にする
			const bool isActive = isCounting && (number == COUNT - i);
			m_cameras[i].SetPositionEnabled(isActive);
			m_cameras[i].SetLookatEnabled(isActive);
			m_cameras[i].SetBlendTime(0.0f);
		}
	}

	void StartObject::SyncCameraSRT()
	{
		for (auto& camera : m_cameras)
		{
			camera.SetSRT(GetSRT());
		}
	}

	std::string StartObject::GetTypeName() const
	{
		return "StartObject";
	}

	bool StartObject::IsCounting() const
	{
		return m_elapsed < STEP_SECONDS * COUNT;
	}

	bool StartObject::IsFinished() const
	{
		return m_elapsed >= STEP_SECONDS * COUNT + START_SECONDS;
	}

	StartObject::Label StartObject::GetLabel() const
	{
		Label label;
		label.offsetY = LABEL_OFFSET_Y;

		float stepStart = 0.0f;		//	この文字が出始めた時間(秒)
		if (IsCounting())
		{
			const int step = static_cast<int>(m_elapsed / STEP_SECONDS);
			label.texturePath = NUMBER_PATHS[step];
			label.width = NUMBER_WIDTH;
			label.height = NUMBER_HEIGHT;
			stepStart = step * STEP_SECONDS;
		}
		else
		{
			label.texturePath = START_PATH;
			label.width = START_WIDTH;
			label.height = START_HEIGHT;
			stepStart = STEP_SECONDS * COUNT;
		}

		//	出た直後は大きく、すぐ等倍になる
		const float t = std::clamp((m_elapsed - stepStart) / POP_SECONDS, 0.0f, 1.0f);
		label.scale = POP_SCALE + (1.0f - POP_SCALE) * t;
		return label;
	}
}
