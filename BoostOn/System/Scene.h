#pragma once
#include<string>
#include<cstdint>
#include<vector>
#include"System/GameObjectManager.h"
#include"Camera.h"
#include<unordered_map>
#include"System/PostProcess.h"
#include"System/LightManager.h"
#include"System/EffectManager.h"
#include"UIManager.h"
#include"System/PreviewModeUI.h"
#include"System/EffectPreviewUI.h"
#include"System/SkyDome.h"

#include"System/SoundManager.h"
namespace System
{
	namespace Scene
	{
		/// <summary>
		/// シーンの基底クラス
		/// </summary>
		class Scene
		{
		private:
			Camera m_camera;
			std::unordered_map<std::string, Camera> m_subCameras;	//	モニターなどに映す絵を撮るカメラ(名前で管理)
			std::uint64_t m_deltaTame = 0.0f;

			void UpdateDepthOfField();	//	調整値がONなら、ポストエフェクトに被写界深度を選んで値を渡す


			//	本番より後で撮ると、モニターの絵が1フレーム遅れるので注意
			int m_subCameraLimit = 5;	//	このシーンで作れるサブカメラの台数
			void DrawSubCameras();	//	サブカメラの絵を撮る(本番の描画より前に呼ぶ)


			//	各マネージャー
			Light::LightManager m_lightManager;
			Effect::EffectManager m_effectManager;
			GameObject::GameObjectManager m_gameObjectManager;
			SoundManager m_soundManager;


			Debug::PreviewModeUI m_previewModeUI;
			Debug::EffectPreviewUI m_effectPreviewUI;	//	プレビュー中のエフェクト確認ウィンドウ
			SkyDome m_skyDome;		//	空と太陽、シャドウマップ

		protected:
			//	派生クラスでの記述をする
			virtual void OnInit() = 0;
			virtual void OnUninit() = 0;
			virtual void OnUpdate() = 0;
			virtual void OnDraw() = 0;
			//	シーンのデバッグ用の見た目(カメラレールや当たり判定の可視化など)。本番用の見た目はOnDrawに書く
			//	純粋仮想にはしない。既定は「デバッグ表示なし」。「Debug Draw」がONのときだけ呼ばれる
			virtual void OnDebugDraw() {}
			//	プレビュー(自由視点)モード中だけ毎フレーム呼ばれる(この間OnUpdateは呼ばれない)。既定は何もしない
			virtual void OnPreviewUpdate() {}
			//	被写界深度の自動ピントを合わせる位置。合わせる物が無いシーンは false(手動の距離を使う)
			virtual bool GetFocusPosition(Vector3& /*_outPosition*/) const { return false; }
			//	ピントを合わせる物の向き(ヨー。ラジアン)と、カメラポイントの影響の度合い(0〜1)。被写界深度の距離方式で使う
			virtual float GetFocusYaw() const { return 0.0f; }
			virtual float GetCameraPointBlend() const { return 0.0f; }

		public:
			Scene() = default;
			//	SceneManagerが unique_ptr<Scene> で持つので、派生シーンのメンバーも破棄されるように仮想にする
			virtual ~Scene()=default;

			void Init();
			void Uninit();
			void Update(const float& _tame);
			void Draw();

			void ChangeScene(std::string _sceneName);

			std::uint64_t& GetDeltaTame();

			//	インスタンスを入手
			Camera& GetCamera();
			//	サブカメラの台数の上限(どのシーンでも、これより多くは作れない)
			static constexpr int MAX_SUB_CAMERA_COUNT = 5;
			//	このシーンで作れる台数を決める(0 〜 MAX_SUB_CAMERA_COUNT。既定は最大)。すでにあるカメラは消さない
			void SetSubCameraLimit(int _limit);
			int GetSubCameraLimit() const { return m_subCameraLimit; }
			//	サブカメラを追加する(同じ名前があれば、それを返す)。上限の台数に達していれば作らずにnullptr
			//	返したポインタは、削除するかシーンが終了するまで使える
			Camera* AddSubCamera(const std::string& _name, UINT _width = 640, UINT _height = 360);
			//	名前のサブカメラ。無ければnullptr
			Camera* GetSubCamera(const std::string& _name);
			//	名前のサブカメラを削除する。映していたモニターは真っ黒になる。無ければfalse
			bool RemoveSubCamera(const std::string& _name);
			GameObject::GameObjectManager& GetGameObjectManager();
			SoundManager& GetSoundManager() { return m_soundManager; }
			Light::LightManager& GetLightManager() { return m_lightManager; }
			Effect::EffectManager& GetEffectManager() { return m_effectManager; }
			UI::UIManager& GetUIManager() { return UI::UIManager::GetInstance(); }
			SkyDome& GetSkyDome() { return m_skyDome; }
		};



	}



}