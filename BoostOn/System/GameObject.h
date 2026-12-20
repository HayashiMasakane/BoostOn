#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include"System/Transform.h"
#include"System/CollisionManager.h"

namespace System
{
	namespace GameObject
	{
		/// <summary>
		/// ゲームオブジェクトの基底クラス
		/// </summary>
		class GameObject
		{
		private:
			SRT m_srt;

			//	持っている物(カメラの位置・エフェクトなど)の調整欄。名前と、中身を描く関数の組
			std::vector<std::pair<std::string, std::function<void()>>> m_debugUIs;

			//	このオブジェクトの当たり判定(1つのオブジェクトがいくつ持ってもよい)
			std::vector<std::unique_ptr<Collision::Collider>> m_colliders;
			bool m_isNoCollision = false;	//	trueなら、このオブジェクトは当たり判定を持たない(持っている当たり判定も調べない)

		protected:
			//	当たり判定を追加する(位置・回転・大きさはこのオブジェクトのものを使う)。_isMovableは押し戻して動かしてよいか
			Collision::Collider* AddCollider(Collision::ColliderShape _shape, bool _isMovable);

			//	派生オブジェクトの記述をする
			virtual void OnInit() = 0;
			virtual void OnUninit() = 0;
			virtual void OnUpdate(const std::uint64_t& _deltaTime) = 0;
			virtual void OnDraw() = 0;
			//	デバッグ用の見た目(当たり判定の可視化など)。本番用の見た目はOnDrawに書き、こちらには書かない
			//	純粋仮想にはしない。既定は「デバッグ表示なし」
			virtual void OnDebugDraw() {}

			//	持っている物の調整欄を出したい派生クラスは、これを上書きして、中でSetDebugUIを呼ぶ
			//	Object Detailsを描くたびに呼ばれる
			virtual void GetDebugUIs() {}

			//	調整欄を1つ登録する(GetDebugUIsの中で呼ぶ)。同じ名前は置き換え、_drawが空なら登録しない
			void SetDebugUI(const std::string& _name, std::function<void()> _draw);


		public:
			//	派生クラスをunique_ptr<GameObject>経由でdeleteするため、仮想デストラクタにする
			virtual ~GameObject() = default;

			void Init();
			void Uninit();
			void Update(const std::uint64_t& _deltaTime);
			void Draw();
			void DebugDraw() { OnDebugDraw(); }

			void SetSRT(SRT _srt);
			SRT GetSRT();

			//	直近の当たり判定の結果から、どの方向にどれだけ戻すかを返す(位置は変えない。動かすのは派生クラス)
			Vector3 GetPushBack() const;

			//	自身は当たり判定を持たない、にする(既定はfalse)
			void SetNoCollision(bool _isNoCollision);
			bool IsNoCollision() const { return m_isNoCollision; }

			virtual std::string GetTypeName() const = 0;

			//	削除してよいかどうか(既定はtrue。シーン側が生ポインタで持つ単体オブジェクトはfalseにする)
			virtual bool IsDeletable() const { return true; }

			//	シャドウマップに影を落とすかどうか(既定はfalse)。trueなら、太陽の視点でも描画(OnDraw)が呼ばれる
			virtual bool CastsShadow() const { return false; }

			//	半透明のもの(既定はfalse)。trueなら、ほかのオブジェクトをすべて描いた後に描く
			virtual bool IsTransparent() const { return false; }

			//	種類ごとの専用設定(CSVへ保存・読み込みする値)。専用設定を持つ派生クラスだけが上書きする
			//	GetExtraColumnNamesが空なら専用設定なし。GetExtraValuesとSetExtraValuesの値の並びは、列名の並びと一致させる
			virtual std::vector<std::string> GetExtraColumnNames() const { return {}; }
			virtual std::vector<std::string> GetExtraValues() const { return {}; }
			virtual void SetExtraValues(const std::vector<std::string>& _values) {}

			//	プレビューモードのObject Detailsに出す調整欄と、その値のCSV保存・読み込み。
			//	調整する値を持つ派生クラスだけが上書きする(純粋仮想にはしない。既定は「調整項目なし」)
			virtual bool HasTuning() const { return false; }	//	trueなら、Object Detailsで選択したときにDebugDrawTuningUIが呼ばれる
			virtual void DebugDrawTuningUI() {}						//	ImGuiの調整欄を描画する
			virtual bool LoadTuning() { return false; }			//	CSVから値を読み込む。1つでも読めたらtrue
			virtual bool SaveTuning() { return false; }			//	値をCSVへ保存する。成功したらtrue

			//	GetDebugUIsで登録した調整欄を、名前ごとの折りたたみで描く(Object Details用)
			void DebugDrawRegisteredUI();


		};
	}

}

