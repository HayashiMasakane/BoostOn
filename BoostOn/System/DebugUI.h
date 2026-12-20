#pragma once

#include <d3d11.h>
#include <vector>
#include <functional>
#include <utility>

#include "imGui/imgui.h"
#include "imgui/imgui_impl_dx11.h"
#include "imgui/imgui_impl_win32.h"

namespace System
{
    namespace Debug
    {
        class DebugUI {
            //	_ownerと登録された関数のペア。_ownerはRemoveDebugFunctions()で一括削除する際のキーに使う
            static std::vector<std::pair<void*, std::function<void(void)>>> m_debugfunction;
        public:

            // デバッグ表示を使うビルドかどうか(Releaseビルドはfalse)
            static constexpr bool IsEnabled()
            {
#ifdef _DEBUG
                return true;
#else
                return false;
#endif
            }

            static void Init(ID3D11Device* device, ID3D11DeviceContext* context);

            // デバッグ表示関数の登録(_ownerには登録元のthisポインタなどを渡す)
            static void RedistDebugFunction(void* _owner, std::function<void(void)> f);

            // _ownerが登録した分だけまとめて削除する(シーンのUninit()などで呼ぶ想定)
            static void RemoveDebugFunctions(void* _owner);

            static void Render();

            static void DisposeUI();
        };
    }
}
