# ADR-0002：M0 使用 Win32 + 系统 OpenGL 零依赖启动

状态：已定稿（2026-12-26）

## 背景

ADR-0001 确定平台薄层为 SDL2 + GLAD(OpenGL 3.3) + miniaudio。但当前开发机尚未安装 C++ 编译器与第三方依赖管理工具，若 M0 就引入 SDL2/GLAD，会先把时间耗在配环境上，无法验证"工程能跑起来"这个最基本的目标。

## 决策

- M0 使用 **Win32 API + 系统自带 `opengl32.dll`** 建窗口与 OpenGL 3.3 Core 上下文，通过 `wglCreateContextAttribsARB` 申请 3.3 core，失败时降级兼容上下文。
- 平台层抽象为 `IWindow` 接口（`Create / Poll / SwapBuffers / SetTitle / ClientSize / Destroy`），Win32 实现在 `src/platform/Win32Window.cpp`。
- **M1 切换 SDL2 + GLAD 时，只需新增 `SdlWindow.cpp` 并替换 `CreatePlatformWindow()`，核心层与玩法层零改动。**
- 输入在 M0 用简化鼠标位移（窗口居中回绕），M2 再做原始鼠标输入（Raw Input）。

## 影响

- M0 零外部依赖：只要装上 MSVC 或 MinGW-w64，CMake 一条命令即可构建。
- 帧时间 HUD 在 M0 通过窗口标题栏显示（零 GL 文本依赖）；M4 再做自绘 HUD。
