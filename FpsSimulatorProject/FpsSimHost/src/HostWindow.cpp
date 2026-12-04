#include "HostWindow.h"

#include <windowsx.h>
#include <algorithm>
#include <cstring>

HostWindow::~HostWindow() {
    Destroy();
}

bool HostWindow::Create(const wchar_t* title, int width, int height, bool showWindow) {
    m_width = std::max(320, width);
    m_height = std::max(240, height);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = StaticWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"FpsSimHostWindowClass";
    RegisterClassExW(&wc);

    RECT rc{ 0, 0, m_width, m_height };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    m_hwnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        title,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, wc.hInstance, this);

    if (!m_hwnd) {
        return false;
    }

    if (showWindow) {
        ShowWindow(m_hwnd, SW_SHOW);
        UpdateWindow(m_hwnd);
    }
    return true;
}

void HostWindow::Destroy() {
    if (m_cursorHidden) {
        ShowCursor(TRUE);
        m_cursorHidden = false;
    }
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
}

void HostWindow::SetTitle(const std::string& title) {
    if (m_hwnd) {
        SetWindowTextA(m_hwnd, title.c_str());
    }
}

bool HostWindow::PumpMessages(bool& outQuitRequested) {
    outQuitRequested = false;
    std::memcpy(m_prevKeys, m_currKeys, sizeof(m_currKeys));

    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            outQuitRequested = true;
            return false;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return true;
}

bool HostWindow::ConsumeKeyPress(int vk) {
    if (vk < 0 || vk >= 256) return false;
    return m_currKeys[vk] && !m_prevKeys[vk];
}

void HostWindow::BeginFrameInput(SimInputState& outInput, bool fpsMouseCapture) {
    std::memset(&outInput, 0, sizeof(outInput));
    outInput.viewportWidth = m_width;
    outInput.viewportHeight = m_height;

    const bool activeCapture = fpsMouseCapture && m_focused;
    if (activeCapture && !m_cursorHidden) {
        ShowCursor(FALSE);
        m_cursorHidden = true;
        RECT rect{};
        GetClientRect(m_hwnd, &rect);
        POINT center{ (rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2 };
        ClientToScreen(m_hwnd, &center);
        SetCursorPos(center.x, center.y);
        m_accumDeltaX = 0.0f;
        m_accumDeltaY = 0.0f;
    } else if (!activeCapture && m_cursorHidden) {
        ShowCursor(TRUE);
        m_cursorHidden = false;
    }

    POINT cursor{};
    GetCursorPos(&cursor);
    if (activeCapture) {
        RECT rect{};
        GetClientRect(m_hwnd, &rect);
        POINT center{ (rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2 };
        POINT centerScreen = center;
        ClientToScreen(m_hwnd, &centerScreen);
        outInput.mouseDeltaX = static_cast<float>(cursor.x - centerScreen.x);
        outInput.mouseDeltaY = static_cast<float>(cursor.y - centerScreen.y);
        SetCursorPos(centerScreen.x, centerScreen.y);
        outInput.mouseX = static_cast<float>(center.x);
        outInput.mouseY = static_cast<float>(center.y);
    } else {
        ScreenToClient(m_hwnd, &cursor);
        outInput.mouseX = static_cast<float>(cursor.x);
        outInput.mouseY = static_cast<float>(cursor.y);
        outInput.mouseDeltaX = 0.0f;
        outInput.mouseDeltaY = 0.0f;
    }

    const bool leftDown = m_focused && ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
    const bool rightDown = m_focused && ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);

    outInput.leftMouseDown = leftDown ? 1 : 0;
    outInput.leftMousePressed = (leftDown && !m_prevLeftDown) ? 1 : 0;
    outInput.rightMouseDown = rightDown ? 1 : 0;
    outInput.firePressed = (!fpsMouseCapture) ? 0 : outInput.leftMousePressed;

    m_prevLeftDown = leftDown;

    for (int i = 0; i < 256; ++i) {
        outInput.keysDown[i] = (m_focused && m_currKeys[i]) ? 1 : 0;
    }
}

LRESULT CALLBACK HostWindow::StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    HostWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<HostWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<HostWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->HandleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT HostWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    if (m_msgCb && m_msgCb(msg, wParam, lParam)) {
        // Still track key state even if DLL consumed the event
    }

    switch (msg) {
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                m_width = std::max(1, static_cast<int>(LOWORD(lParam)));
                m_height = std::max(1, static_cast<int>(HIWORD(lParam)));
                if (m_resizeCb) {
                    m_resizeCb(m_width, m_height);
                }
            }
            return 0;

        case WM_SETFOCUS:
            m_focused = true;
            return 0;

        case WM_KILLFOCUS:
            m_focused = false;
            std::memset(m_currKeys, 0, sizeof(m_currKeys));
            if (m_cursorHidden) {
                ShowCursor(TRUE);
                m_cursorHidden = false;
            }
            return 0;

        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (wParam < 256) {
                m_currKeys[wParam] = true;
            }
            return 0;

        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (wParam < 256) {
                m_currKeys[wParam] = false;
            }
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(m_hwnd, msg, wParam, lParam);
}
