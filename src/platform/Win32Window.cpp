#include "platform/Window.h"
#include "core/Log.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>

namespace tl {
namespace {

constexpr const char* kClassName = "TightLoopWindowClass";
constexpr int kWglMajorVersionArb = 0x2091;
constexpr int kWglMinorVersionArb = 0x2092;
constexpr int kWglProfileMaskArb = 0x9126;
constexpr int kWglCoreProfileBitArb = 0x00000001;

using CreateContextAttribsProc = HGLRC (WINAPI*)(HDC, HGLRC, const int*);

class Win32Window : public IWindow {
public:
    bool keys_[256] = {};
    bool key_pressed_[256] = {};
    int client_w_ = 0;
    int client_h_ = 0;
    bool mouse_left_ = false;
    bool mouse_right_ = false;
    bool mouse_left_pressed_ = false;
    bool mouse_right_pressed_ = false;

    bool Create(const WindowConfig& cfg) override {
        WNDCLASSEXA wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleA(nullptr);
        wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
        wc.lpszClassName = kClassName;
        if (!RegisterClassExA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            Log::Error("RegisterClassExA failed: %lu", GetLastError());
            return false;
        }

        RECT rect{0, 0, cfg.width, cfg.height};
        AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0);
        hwnd_ = CreateWindowExA(0, kClassName, cfg.title, WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT,
                                rect.right - rect.left, rect.bottom - rect.top,
                                nullptr, nullptr, wc.hInstance, nullptr);
        if (!hwnd_) {
            Log::Error("CreateWindowExA failed: %lu", GetLastError());
            return false;
        }
        SetWindowLongPtrA(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        client_w_ = cfg.width;
        client_h_ = cfg.height;

        hdc_ = GetDC(hwnd_);
        PIXELFORMATDESCRIPTOR pfd{};
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        pfd.cStencilBits = 8;
        const int fmt = ChoosePixelFormat(hdc_, &pfd);
        if (fmt == 0 || !SetPixelFormat(hdc_, fmt, &pfd)) {
            Log::Error("SetPixelFormat failed");
            return false;
        }

        HGLRC temp = wglCreateContext(hdc_);
        if (!temp) {
            Log::Error("wglCreateContext failed: %lu", GetLastError());
            return false;
        }
        wglMakeCurrent(hdc_, temp);

        auto create_attribs = reinterpret_cast<CreateContextAttribsProc>(
            wglGetProcAddress("wglCreateContextAttribsARB"));
        HGLRC modern = nullptr;
        if (create_attribs) {
            const int attribs[] = {
                kWglMajorVersionArb, 3,
                kWglMinorVersionArb, 3,
                kWglProfileMaskArb, kWglCoreProfileBitArb,
                0
            };
            modern = create_attribs(hdc_, nullptr, attribs);
        }
        if (modern) {
            wglMakeCurrent(hdc_, modern);
            wglDeleteContext(temp);
            hglrc_ = modern;
            Log::Info("OpenGL 3.3 Core context created");
        } else {
            Log::Warn("OpenGL 3.3 Core unavailable, falling back to compatibility context");
            hglrc_ = temp;
        }

        ShowWindow(hwnd_, SW_SHOW);
        SetForegroundWindow(hwnd_);
        return true;
    }

    bool Poll(InputState& input) override {
        MSG msg{};
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return false;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        input.mouse_dx = 0;
        input.mouse_dy = 0;
        input.mouse_left = mouse_left_;
        input.mouse_right = mouse_right_;
        input.mouse_left_pressed = mouse_left_pressed_;
        input.mouse_right_pressed = mouse_right_pressed_;
        mouse_left_pressed_ = false;
        mouse_right_pressed_ = false;
        for (int i = 0; i < 256; ++i) {
            input.keys[i] = keys_[i];
            input.key_pressed[i] = key_pressed_[i];
            key_pressed_[i] = false;
        }

        if (hwnd_ && GetForegroundWindow() == hwnd_ && client_w_ > 0 && client_h_ > 0) {
            POINT center{client_w_ / 2, client_h_ / 2};
            ClientToScreen(hwnd_, &center);
            POINT cur{};
            if (GetCursorPos(&cur)) {
                input.mouse_dx = cur.x - center.x;
                input.mouse_dy = cur.y - center.y;
                SetCursorPos(center.x, center.y);
            }
        }
        return true;
    }

    void SwapBuffers() override {
        if (hdc_) ::SwapBuffers(hdc_);
    }

    void SetTitle(const char* title) override {
        if (hwnd_) SetWindowTextA(hwnd_, title);
    }

    void ClientSize(int& w, int& h) const override {
        w = client_w_;
        h = client_h_;
    }

    void Destroy() override {
        if (hglrc_) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(hglrc_);
            hglrc_ = nullptr;
        }
        if (hdc_ && hwnd_) {
            ReleaseDC(hwnd_, hdc_);
            hdc_ = nullptr;
        }
        if (hwnd_) {
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
    }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
        auto* self = reinterpret_cast<Win32Window*>(GetWindowLongPtrA(hwnd, GWLP_USERDATA));
        switch (msg) {
        case WM_KEYDOWN: {
            const int vk = static_cast<int>(wparam);
            if (self && vk >= 0 && vk < 256) {
                if (!self->keys_[vk]) self->key_pressed_[vk] = true;
                self->keys_[vk] = true;
            }
            return 0;
        }
        case WM_KEYUP: {
            const int vk = static_cast<int>(wparam);
            if (self && vk >= 0 && vk < 256) self->keys_[vk] = false;
            return 0;
        }
        case WM_LBUTTONDOWN:
            if (self) {
                if (!self->mouse_left_) self->mouse_left_pressed_ = true;
                self->mouse_left_ = true;
            }
            return 0;
        case WM_LBUTTONUP:
            if (self) self->mouse_left_ = false;
            return 0;
        case WM_RBUTTONDOWN:
            if (self) {
                if (!self->mouse_right_) self->mouse_right_pressed_ = true;
                self->mouse_right_ = true;
            }
            return 0;
        case WM_RBUTTONUP:
            if (self) self->mouse_right_ = false;
            return 0;
        case WM_SIZE:
            if (self) {
                self->client_w_ = static_cast<int>(LOWORD(lparam));
                self->client_h_ = static_cast<int>(HIWORD(lparam));
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcA(hwnd, msg, wparam, lparam);
        }
    }

    HWND hwnd_ = nullptr;
    HDC hdc_ = nullptr;
    HGLRC hglrc_ = nullptr;
};

} // namespace

IWindow* CreatePlatformWindow() {
    return new Win32Window();
}

} // namespace tl
