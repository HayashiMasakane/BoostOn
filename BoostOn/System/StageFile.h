#pragma once
#include<string>

namespace System
{
	namespace GameObject
	{
		class GameObjectManager;
	}

	//	ステージ(配置したオブジェクト)のCSV保存・読み込みのうち、シーンや種類に依存しない共通部分
	//	共通CSV: ObjectId,Type,PosX,PosY,PosZ,RotX,RotY,RotZ,ScaleX,ScaleY,ScaleZ
	//	専用CSV: 「ベース名_型名.csv」。ObjectIdと、その種類の専用設定の列だけを持つ(専用設定を持つ種類のみ作られる)
	namespace StageFile
	{
		//	今存在する全オブジェクトを共通CSVへ書き出し、専用設定を持つ種類は専用CSVも書き出す
		bool Save(GameObject::GameObjectManager& _gameObjectManager, const std::string& _path);

		//	生成済みのオブジェクトへ、専用CSVの値をObjectIdで照合して反映する(共通CSVからの生成後に呼ぶ)
		//	専用CSVが無い種類、専用CSVに行が無いオブジェクトは、初期値のままにする
		void LoadExtraSettings(GameObject::GameObjectManager& _gameObjectManager, const std::string& _path);
	}
}
