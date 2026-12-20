//-----------------------------------------------------------------------------
// Includes
//-----------------------------------------------------------------------------
#include <Windows.h>
#include <cstdint>
#include "Application.h"
#include "resource.h"
#include"Game.h"
#include"System/imgui/imgui.h"
#include"System/MouseInput.h"
#include"System/SceneManager.h"


//-----------------------------------------------------------------------------
// Constant Values.
//-----------------------------------------------------------------------------
constexpr auto ClassName = TEXT("BoostOn");        //!< ウィンドウクラス名.
constexpr auto WindowName = TEXT("BoostOn");        //!< ウィンドウ名.

//-----------------------------------------------------------------------------
// Class Static
//-----------------------------------------------------------------------------
HINSTANCE  Application::m_hInst;        //!< インスタンスハンドルです.
HWND       Application::m_hWnd;         //!< ウィンドウハンドルです.
uint32_t   Application::m_Width;        //!< ウィンドウの横幅です.
uint32_t   Application::m_Height;       //!< ウィンドウの縦幅です.

uint32_t   Application::m_PendingWidth;     //!< リサイズ待ちの横幅です.
uint32_t   Application::m_PendingHeight;    //!< リサイズ待ちの縦幅です.
bool       Application::m_ResizePending;    //!< リサイズ待ちがあるかどうかです.
bool       Application::m_InSizeMove;       //!< ドラッグでサイズ変更中かどうかです.
// ImGuiのWin32プロシージャハンドラ(マウス対応)
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);


///////////////////////////////////////////////////////////////////////////////
// Application class
///////////////////////////////////////////////////////////////////////////////

/**
 * @brief コンストラクタです.
 * @param width ウィンドウの横幅です.
 * @param height ウィンドウの縦幅です.
 * @details ウィンドウのサイズを初期化し、タイマー精度を設定します。
 */
Application::Application(uint32_t width, uint32_t height)
{
	m_Height = height;
	m_Width = width;

	timeBeginPeriod(1);
}

/**
 * @brief デストラクタです.
 * @details タイマー精度を元に戻します。
 */
Application::~Application()
{
	timeEndPeriod(1);
}

/**
 * @brief アプリケーションを実行します.
 * @details 初期化に成功した場合、メインループを開始します。
 */
void Application::Run()
{
	if (InitApp())
	{
		MainLoop();
	}

	TermApp();
}

/**
 * @brief アプリケーションの初期化を行います.
 * @return 初期化が成功した場合にtrueを返します。
 * @details ウィンドウの初期化が含まれます。
 */
bool Application::InitApp()
{
	// ウィンドウの初期化.
	if (!InitWnd())
	{
		return false;
	}

	// 正常終了.
	return true;
}

/**
 * @brief アプリケーションの終了処理を行います.
 * @details ウィンドウの終了処理が含まれます。
 */
void Application::TermApp()
{
	// ウィンドウの終了処理.
	TermWnd();
}

/**
 * @brief ウィンドウを初期化します.
 * @return 初期化に成功した場合にtrueを返します。
 * @details ウィンドウクラスの登録とウィンドウの生成を行います。
 */
bool Application::InitWnd()
{
	// インスタンスハンドルを取得.
	auto hInst = GetModuleHandle(nullptr);
	if (hInst == nullptr)
	{
		return false;
	}

	// ウィンドウの設定.
	WNDCLASSEX wc = {};
	wc.cbSize = sizeof(WNDCLASSEX);
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = WndProc;
	// アイコンは Asset\Icon\app.ico. 画像が無いときは Windows 標準のアイコンを使う.
	wc.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_APPICON));
	if (wc.hIcon == nullptr)
	{
		wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
	}
	wc.hCursor = LoadCursor(hInst, IDC_ARROW);
	wc.hbrBackground = GetSysColorBrush(COLOR_BACKGROUND);
	wc.lpszMenuName = nullptr;
	wc.lpszClassName = ClassName;
	wc.hIconSm = nullptr;    // 小アイコンは hIcon の画像から合うサイズが自動で選ばれる.

	// ウィンドウの登録.
	if (!RegisterClassEx(&wc))
	{
		return false;
	}

	// インスタンスハンドル設定.
	m_hInst = hInst;

	// ウィンドウのサイズを設定.
	RECT rc = {};
	rc.right = static_cast<LONG>(m_Width);
	rc.bottom = static_cast<LONG>(m_Height);

	// ウィンドウサイズを調整.
	auto style = WS_OVERLAPPEDWINDOW;
	AdjustWindowRect(&rc, style, FALSE);

	// ウィンドウを生成.
	m_hWnd = CreateWindowEx(
		0,
		ClassName,
		WindowName,
		style,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		rc.right - rc.left,
		rc.bottom - rc.top,
		nullptr,
		nullptr,
		m_hInst,
		nullptr);

	if (m_hWnd == nullptr)
	{
		return false;
	}

	// ウィンドウを表示.
	ShowWindow(m_hWnd, SW_SHOWNORMAL);

	// ウィンドウを更新.
	UpdateWindow(m_hWnd);

	// ウィンドウにフォーカスを設定.
	SetFocus(m_hWnd);

	// マウス入力の初期化.
	System::Input::MouseInput::GetInstance().Init(m_hInst, m_hWnd, static_cast<int>(m_Width), static_cast<int>(m_Height));

	// 正常終了.
	return true;
}

/**
 * @brief ウィンドウの終了処理を行います.
 * @details ウィンドウクラスの登録解除を行います。
 */
void Application::TermWnd()
{
	// ウィンドウの登録を解除.
	if (m_hInst != nullptr)
	{
		UnregisterClass(ClassName, m_hInst);
	}

	m_hInst = nullptr;
	m_hWnd = nullptr;
}

/**
 * @brief メインループを実行します.
 * @details メッセージを処理します。WM_QUITメッセージを受け取るまで続きます。
 */
void Application::MainLoop()
{
	MSG msg = {};

	GameInit();

	while (WM_QUIT != msg.message)
	{
		if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE) == TRUE)
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		else
		{
			if (ApplyPendingResize())
			{
				continue;
			}

			GameLoop();
		}
	}

	GameUninit();

}

/**
 * @brief ウィンドウプロシージャです.
 * @param hWnd ウィンドウハンドルです.
 * @param msg メッセージです.
 * @param wp WPARAM パラメータです.
 * @param lp LPARAM パラメータです.
 * @return 処理結果を返します.
 * @details ウィンドウのメッセージを処理します。
 */
LRESULT CALLBACK Application::WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
#ifdef _DEBUG
	//	Releaseビルドはデバッグ画面を描かないので、ImGuiへ入力を渡さない(渡すと処理されずに溜まり続ける)
	if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wp, lp))
	{
		return true;
	}
#endif

	switch (msg)
	{
	case WM_SIZE:
	{
		// 最小化中(0x0)は無視する。実際の反映はメインループで行う
		const uint32_t width = LOWORD(lp);
		const uint32_t height = HIWORD(lp);
		if (wp != SIZE_MINIMIZED && width > 0 && height > 0)
		{
			m_PendingWidth = width;
			m_PendingHeight = height;
			m_ResizePending = true;
		}
	}
	break;

	case WM_ENTERSIZEMOVE:
	{
		m_InSizeMove = true;
	}
	break;

	case WM_EXITSIZEMOVE:
	{
		m_InSizeMove = false;
	}
	break;

	case WM_DESTROY:
	{
		PostQuitMessage(0);
	}
	break;

	default:
	{ /* DO_NOTHING */ }
	break;
	}

	return DefWindowProc(hWnd, msg, wp, lp);
}

/**
 * @brief クライアント領域のサイズを指定して、ウィンドウの大きさを変更します.
 * @param width 新しい横幅です.
 * @param height 新しい縦幅です.
 */
void Application::SetScreenSize(const uint32_t& _width, const uint32_t& _height)
{
	if (m_hWnd == nullptr || _width == 0 || _height == 0)
	{
		return;
	}


	// 最大化中だとサイズ指定が効かないので、元に戻す
	if (IsZoomed(m_hWnd))
	{
		ShowWindow(m_hWnd, SW_RESTORE);
	}


	RECT rc = {};
	rc.right = static_cast<LONG>(_width);
	rc.bottom = static_cast<LONG>(_height);
	AdjustWindowRect(&rc, static_cast<DWORD>(GetWindowLongPtr(m_hWnd, GWL_STYLE)), FALSE);


	SetWindowPos(m_hWnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/**
 * @brief WM_SIZEで溜めたサイズ変更を描画側へ反映します.
 * @details ドラッグ中は毎回作り直さず、ドラッグが終わってから1回だけ反映します。
 */
bool Application::ApplyPendingResize()
{
	if (!m_ResizePending || m_InSizeMove)
	{
		return false;
	}

	//	シーンの読み込み中は、描画先を作り直さない(読み込み側のスレッドと重なるため)。読み込みが終わってから反映する
	if (System::Scene::SceneManager::GetInstanse().IsLoading())
	{
		return false;
	}

	m_ResizePending = false;
	if (m_PendingWidth == m_Width && m_PendingHeight == m_Height)
	{
		return false;
	}

	m_Width = m_PendingWidth;
	m_Height = m_PendingHeight;

	GameResize(m_Width, m_Height);
	return true;
}
