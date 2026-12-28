#include <windows.h>
#include <strsafe.h>
#include <ole2.h>
#include <olectl.h>
#include "resource.h"

#define MAX_CHARS 128
#define IDC_BUTTON 1001
#define IDC_EDIT 1002

static IPicture *pPicture = NULL;
static HWND hButton;
static HWND hEdit;
static HFONT hFont;

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static int DpiScale(int value, UINT dpi);

static void OnSubmit(HWND hWnd, HWND hEdit);

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	OleInitialize(NULL);
	UINT dpi = GetDpiForSystem();
	HANDLE hMutex = CreateMutexW(NULL, FALSE, L"MyMutex");
	if (!hMutex) {
		MessageBoxExW(NULL, L"互斥锁创建失败", L"互斥锁", MB_ICONERROR | MB_OK, 0);
		return -1;
	}
	if (GetLastError() == ERROR_ALREADY_EXISTS) {
		MessageBoxExW(NULL, L"当前已有实例运行中，请勿重复运行！", L"重复运行", MB_ICONWARNING | MB_OK, 0);
		HWND hOldWnd = FindWindowExW(NULL, NULL, L"MyWindowClass", L"姓名采集器（试行）");
		SetForegroundWindow(hOldWnd);
		return 0;
	}

	WNDCLASSEXW wc = {0};
	wc.cbSize = sizeof(wc);
	wc.hInstance = hInstance;
	wc.lpszClassName = L"MyWindowClass";
	wc.lpfnWndProc = WndProc;
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDC_MAIN_ICON));
	wc.hIconSm = LoadIconW(hInstance, MAKEINTRESOURCEW(IDC_MAIN_ICON));
	wc.style = CS_HREDRAW | CS_VREDRAW;
	if (!RegisterClassExW(&wc)) return -1;

	HWND hWnd = CreateWindowExW(0, wc.lpszClassName, L"姓名采集器（试行）", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
								CW_USEDEFAULT, DpiScale(1000, dpi), DpiScale(650, dpi), NULL, NULL, hInstance, NULL);
	if (!hWnd) return -1;

	ShowWindow(hWnd, nCmdShow);
	UpdateWindow(hWnd);

	MSG msg = {0};
	while (GetMessage(&msg, NULL, 0, 0)) {
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	OleUninitialize();
	return (int)msg.wParam;
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	UINT dpi = GetDpiForWindow(hWnd);
	switch (msg) {
		case WM_CREATE: {
			HINSTANCE hInst = GetModuleHandleW(NULL);
			hButton = CreateWindowExW(0, L"BUTTON", L"提交", WS_CHILD | WS_VISIBLE, DpiScale(100, dpi),
									  DpiScale(100, dpi), DpiScale(135, dpi), DpiScale(30, dpi), hWnd,
									  (HMENU)IDC_BUTTON, hInst, NULL);
			if (!hButton) return -1;
			hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"请在此处输入姓名", WS_CHILD | WS_VISIBLE,
									DpiScale(250, dpi), DpiScale(100, dpi), DpiScale(600, dpi), DpiScale(30, dpi), hWnd,
									(HMENU)IDC_EDIT, hInst, NULL);
			if (!hEdit) return -1;

			hFont = CreateFontW(-DpiScale(24, dpi), 0, 0, 0, FW_NORMAL,FALSE, FALSE, FALSE,DEFAULT_CHARSET,
								OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH | FF_SWISS,
								L"仿宋");

			if (hFont) {
				SendMessageW(hButton, WM_SETFONT, (WPARAM)hFont, TRUE);
				SendMessageW(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
			}

			HRSRC hRes = FindResourceW(hInst, MAKEINTRESOURCEW(IDR_JPG_BG), L"JPG");
			if (!hRes) return -1;

			HGLOBAL hResData = LoadResource(hInst, hRes);
			if (!hResData) return -1;

			LPVOID pData = LockResource(hResData);
			DWORD nSize = SizeofResource(hInst, hRes);
			if (!pData || nSize == 0) return -1;

			HGLOBAL hGlobal = GlobalAlloc(GPTR, nSize);
			if (!hGlobal) return -1;
			memcpy(hGlobal, pData, nSize);

			IStream *pStream = NULL;
			if (FAILED(CreateStreamOnHGlobal(hGlobal, TRUE, &pStream))) {
				GlobalFree(hGlobal);
				return -1;
			}

			HRESULT hr = OleLoadPicture(pStream, (LONG)nSize, TRUE,
										&IID_IPicture, (LPVOID *)&pPicture);
			pStream->lpVtbl->Release(pStream);
			GlobalFree(hGlobal);

			if (FAILED(hr) || !pPicture) return -1;
			return 0;
		}
		case WM_ERASEBKGND:
			return 1;
		case WM_PAINT: {
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hWnd, &ps);
			RECT rc;
			GetClientRect(hWnd, &rc);

			if (pPicture) {
				OLE_XSIZE_HIMETRIC himW = 0;
				OLE_YSIZE_HIMETRIC himH = 0;
				pPicture->lpVtbl->get_Width(pPicture, &himW);
				pPicture->lpVtbl->get_Height(pPicture, &himH);

				LONG winW = rc.right - rc.left;
				LONG winH = rc.bottom - rc.top;

				if (himW > 0 && himH > 0 && winW > 0 && winH > 0) {
					double sx = (double)winW / himW;
					double sy = (double)winH / himH;
					double scale = (sx > sy) ? sx : sy;

					LONG srcW = (LONG)(winW / scale);
					LONG srcH = (LONG)(winH / scale);
					LONG srcX = (himW - srcW) / 2;
					LONG srcY = (himH + srcH) / 2;

					pPicture->lpVtbl->Render(pPicture, hdc, 0, 0, winW, winH, srcX, srcY, srcW, -srcH, NULL);
				}
			}

			EndPaint(hWnd, &ps);
			return 0;
		}
		case WM_COMMAND:
			switch (LOWORD(wParam)) {
				case IDC_BUTTON:
					if (HIWORD(wParam) == BN_CLICKED) OnSubmit(hWnd, hEdit);
					break;
				default:
					break;
			}
			return 0;
		case WM_CLOSE: {
			int ret = MessageBoxExW(hWnd, L"确认关闭？", L"确认",
									MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2, 0);
			if (ret == IDOK) DestroyWindow(hWnd);
			return 0;
		}
		case WM_DESTROY:
			if (pPicture) {
				pPicture->lpVtbl->Release(pPicture);
				pPicture = NULL;
			}
			PostQuitMessage(0);
			return 0;
		default:
			return DefWindowProcW(hWnd, msg, wParam, lParam);
	}
}

static int DpiScale(int value, UINT dpi) {
	return MulDiv(value, (int)dpi, 96);
}

static void OnSubmit(HWND hWnd, HWND hEdits) {
	wchar_t text[MAX_CHARS];
	wchar_t msg[MAX_CHARS + 64];
	GetWindowTextW(hEdits, text, MAX_CHARS);
	StringCchPrintfW(msg, MAX_CHARS + 64, L"提交成功!\n%ls", text);
	MessageBoxExW(hWnd, msg, L"提交", MB_OK | MB_ICONINFORMATION | MB_TOPMOST, 0);
}
