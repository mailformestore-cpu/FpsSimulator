#pragma once

#include "SimTypes.h"
#include <Windows.h>
#include <functional>
#include <string>

class HostWindow {
public:
    using ResizeCallback = std::function<void(int, int)>;
    using MessageCallback = std::function<bool(UINT, WPARAM, LPARAM)>;

    HostWindow() = default;
    ~HostWindow();

    bool Create(const wchar_t* title, int width, int height, bool showWindow = true);
    void Destroy();
    void SetTitle(const std::string& title);

    bool PumpMessages(bool& outQuitRequested);
    void BeginFrameInput(SimInputState& outInput, bool fpsMouseCapture);

    HWND GetHwnd() const { return m_hwnd; }
    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }
    bool IsFocused() const { return m_focused; }

    void SetResizeCallback(ResizeCallback cb) { m_resizeCb = std::move(cb); }
    void SetMessageCallback(MessageCallback cb) { m_msgCb = std::move(cb); }

    bool ConsumeKeyPress(int vk);

private:
    static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    HWND m_hwnd = nullptr;
    int m_width = 1280;
    int m_height = 720;
    bool m_focused = true;
    bool m_cursorHidden = false;
    bool m_prevLeftDown = false;
    bool m_prevKeys[256]{};
    bool m_currKeys[256]{};
    POINT m_lastMousePos{};
    bool m_hasMousePos = false;
    float m_accumDeltaX = 0.0f;
    float m_accumDeltaY = 0.0f;

    ResizeCallback m_resizeCb;
    MessageCallback m_msgCb;
};
