#pragma once
#include<string>
#include<vector>
#include"System/Transform.h"

namespace System
{
	namespace Scene
	{
		class Scene;
	}

	namespace GameObject
	{
		class GameObjectManager;
		class GameObject;
	}

	namespace Debug
	{
		//	プレビュー(自由視点)モード中に表示する、ゲームオブジェクト配置・編集用のImGuiウィンドウ
		class PreviewModeUI
		{
		private:
			//	Comboで選べる生成対象の種類
			enum class CreatableType
			{
				Wall,
				CameraPoint,
				Gool,
				StreetLight,
				Tunnel,
				Slope,
				CameraPointGroup,
				SpeedArea,
				MidPoint,
				Ground,
				OneWayWall,
				MonitorObject,
			};

		private:
			std::string m_selectedName;	//	現在選択中のオブジェクトの名前(未選択なら空文字)

			//	生成・編集で共有するTransform値(選択中は選択したオブジェクトの値が入る)
			Vector3 m_pos = { 0.0f, 0.0f, 0.0f };
			Vector3 m_rot = { 0.0f, 0.0f, 0.0f };
			Vector3 m_scale = { 1.0f, 1.0f, 1.0f };

			int m_createTypeIndex = 0;	//	Createコンボで選択中の種類(CreatableTypeへキャストして使う)
			int m_createCount = 0;		//	デバッグ生成したオブジェクトの数(名前が重複しないように連番として使う)

			//	生成・編集で共有するCameraPoint専用の値(選択中がCameraPointならその値、生成時はCameraPoint選択時のみ使う)
			float m_hitRadius = 100.0f;
			float m_cameraOffset[3] = { 0.0f, 0.0f, 0.0f };		//	CameraPointのカメラ位置のオフセット(右、上、後ろ。ポイントの向き基準)
			bool m_isLookatTarget = true;						//	CameraPointを、グループ内の注視点の向け先にするか
			std::string m_nextPointName;
			std::string m_groupName;

			//	選択中がCameraPointGroupのときの専用の値(球の中での、カメラの向きの追従の速さ。0以下なら共通値)
			float m_groupPointTurnSpeed = 0.0f;

			char m_saveFileNameBuf[256] = "Data/GameStage/TestScene.csv";	//	Save欄に入力するファイルパス
			std::string m_saveMessage;										//	直近のSaveの結果(画面に表示する)

		private:
			//	今存在するオブジェクトを名前で選ぶコンボを描画し、選択が変わったらTransform欄を読み込む
			void DebugDrawSelectGameObject(GameObject::GameObjectManager& _gameObjectManager);

			//	名前のオブジェクトを選んで、今の値を入力欄に読み込む
			void SelectGameObject(GameObject::GameObjectManager& _gameObjectManager, const std::string& _name);

			//	画面を左クリックした位置にある物を選ぶ(同じ場所をもう一度クリックすると、奥の物に切り替わる)
			void SelectByClick(GameObject::GameObjectManager& _gameObjectManager, const Matrix4x4& _view, const Matrix4x4& _proj);

			//	選択中のオブジェクトを削除するボタンを描画する(GameObject::IsDeletable()がtrueのものだけ削除できる)
			void DebugDrawDeleteButton(GameObject::GameObjectManager& _gameObjectManager);

			//	Transform欄(Position/Rotation/Scale)を描画する
			//	戻り値: このフレームで値が変更されたか
			bool DebugDrawTransformFields();

			//	生成する種類を選ぶコンボと生成ボタンを描画する
			void DebugDrawCreateGameObject(GameObject::GameObjectManager& _gameObjectManager);

			//	Transform欄の値で指定した型のオブジェクトを1つ生成する(複製にも使える)
			template<typename T>
			void CreateGameObject(GameObject::GameObjectManager& _gameObjectManager, const std::string& _namePrefix);

			//	Transform欄が変更されていれば、選択中のオブジェクトへ書き戻す
			void ApplyTransformToSelected(GameObject::GameObjectManager& _gameObjectManager, bool _changed);

			//	選択中がCameraPoint、または生成タイプがCameraPointの時だけ、当たり判定半径と次のポイントの選択欄を描画する
			//	戻り値: このフレームで値が変更されたか
			bool DebugDrawCameraPointFields(GameObject::GameObjectManager& _gameObjectManager);

			//	CameraPoint欄が変更されていれば、選択中のオブジェクトへ書き戻す
			void ApplyCameraPointFieldsToSelected(GameObject::GameObjectManager& _gameObjectManager, bool _changed);

			//	選択中がCameraPointGroupの時だけ、専用の値の入力欄を描画する
			//	戻り値: このフレームで値が変更されたか
			bool DebugDrawCameraPointGroupFields(GameObject::GameObjectManager& _gameObjectManager);

			//	CameraPointGroup欄が変更されていれば、選択中のオブジェクトへ書き戻す
			void ApplyCameraPointGroupFieldsToSelected(GameObject::GameObjectManager& _gameObjectManager, bool _changed);

			//	ファイル名入力欄とSaveボタンを描画し、押されたら全オブジェクトをCSVへ書き出す
			void DebugDrawSaveButton(GameObject::GameObjectManager& _gameObjectManager);

		public:
			void DebugDraw();

			//	選択中のオブジェクトの座標に、白いワイヤーの球を目印として描く(プレビューモード中のみ)
			//	他のオブジェクトより手前に見えるよう、全オブジェクトの描画後に深度テストを切って重ねる
			//	球の大きさは、カメラからの距離に比例させる(遠くても画面上で同じくらいの大きさに見える)
			void DrawSelectionMarker(GameObject::GameObjectManager& _gameObjectManager, const Vector3& _cameraPos);
		};
	}
}
