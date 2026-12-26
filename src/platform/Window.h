#pragma once

namespace tl {

struct WindowConfig {
    int width = 1280;
    int height = 720;
    const char* title = "TightLoop";
};

struct InputState {
    bool keys[256] = {};
    bool key_pressed[256] = {};
    int mouse_dx = 0;
    int mouse_dy = 0;
    bool mouse_left = false;
    bool mouse_right = false;
    bool mouse_left_pressed = false;
    bool mouse_right_pressed = false;
};

class IWindow {
public:
    virtual ~IWindow() = default;
    virtual bool Create(const WindowConfig& cfg) = 0;
    virtual bool Poll(InputState& input) = 0;
    virtual void SwapBuffers() = 0;
    virtual void SetTitle(const char* title) = 0;
    virtual void ClientSize(int& w, int& h) const = 0;
    virtual void Destroy() = 0;
};

IWindow* CreatePlatformWindow();

} // namespace tl
