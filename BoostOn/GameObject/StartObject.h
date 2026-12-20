#pragma once
#include"System/GameObject.h"
#include"System/CameraPosition.h"
#include"System/CommonTypes.h"
#include<array>
#include<string>

namespace GameObjects
{
	//	スタート画面(3・2・1のカウントダウンと、START)の情報を、すべて持つオブジェクト
	//	  ・カメラ位置が3つ(3、2、1の間に使う。作ると一覧に登録され、壊すと外れて、追従カメラへなめらかに戻る)
	//	  ・時間の数え方(1つの数を何秒出すか、STARTを何秒出すか)
	//	  ・いま出す画像(3・2・1・START)の中身(画像のパス・大きさ・出た直後の拡大)と、それをUIとして出す・消す処理
	//
	//	他のオブジェクトは、持たない・触らない。画像(Image UI)は、UIManager(シングルトン)へ自分で渡して、自分で消す。
	//	「いまカウント中か」などの状態は公開するだけで、車を止める・このオブジェクトを消す、は、Sceneが行う
	//	位置と向きは、Sceneが SetSRT で渡す(プレイヤーのスタート位置)。各カメラ位置は、その向きから見た右・上・後ろで置く
	class StartObject :public System::GameObject::GameObject
	{
	public:
		static constexpr int COUNT = 3;								//	カウントダウンの数(3、2、1)
		static constexpr float STEP_SECONDS = 1.0f;					//	1つの数を出す時間(秒)
		static constexpr float START_SECONDS = 1.0f;				//	STARTを出す時間(秒)。これが過ぎたら IsFinished になる

		//	いま画面に出す画像の中身
		struct Label
		{
			std::string texturePath;	//	画像のパス(3・2・1・START)
			float width = 0.0f;			//	画像の大きさ(ピクセル。等倍のとき)
			float height = 0.0f;
			float scale = 1.0f;		//	拡大率(出た直後は大きく、すぐ等倍になる)
			float offsetY = 0.0f;	//	画面中央からの縦のずれ(ピクセル。+が下)
		};

	private:
		static constexpr const char* IMAGE_UI_NAME = "StartImage";	//	画像を出すUIの名前(UIManagerに登録する名前)

		std::array<System::CameraPosition, COUNT> m_cameras;		//	[0]=3、[1]=2、[2]=1の間のカメラ位置
		float m_elapsed = 0.0f;										//	始まってからの時間(秒)

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw()override;
		void GetDebugUIs()override;

		//	いま出す画像の中身
		Label GetLabel() const;
		//	いま出す画像を、UIとして更新する(UIManagerから名前で探す。持ち続けない)
		void UpdateImage();

		//	3、2、1と数えている間だけ、今の数のカメラ位置を有効にする
		void ApplyActiveCamera();
		//	全カメラ位置に、このオブジェクトの座標・向きを渡す
		void SyncCameraSRT();

	public:
		StartObject();

		std::string GetTypeName() const override;

		//	3、2、1と数えている最中か(この間、Sceneは車を止める。数え終わったら false)
		bool IsCounting() const;
		//	STARTを出し終わったか(Sceneは、このオブジェクトを削除してよい。画像のUIは、削除されるときに自分で消す)
		bool IsFinished() const;
	};
}
