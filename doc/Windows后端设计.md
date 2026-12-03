# Windows 后端设计（Win32 + GDI + DirectWrite）

> 状态：**W1 已实现（2026-12-01 同步）**。
> 目标读者：维护 Windows 窗口/输入/字体/剪贴板后端的人。
> 相关：[平台后端设计](./平台后端设计.md)、[QLWindow API 手册](./手册/ui/QLWindow%20API%20手册.md)、
> [开发规划](./开发规划.md) M6。

## 0. 结论摘要

| 问题 | 决定 |
|---|---|
| 渲染后端 | **Win32 窗口 + GDI**：`CreateDIBSection` 直绘 + `BitBlt` 脏区 |
| 像素格式 | `QL_COLOR_ARGB8888`（内存 BGRA，与 GDI 32bpp `BI_RGB` 兼容） |
| 高 DPI | **Per-Monitor V2**，设备像素 = CSS px × `scale_fx` |
| 默认字体 | **DirectWrite 系统字体**：微软雅黑 UI → 微软雅黑 → Segoe UI → Arial |
| 等宽字体 | Consolas → Cascadia Mono → Courier New |
| 输入法 | `WM_IME_*` + `ImmGetCompositionStringW`；组字文本交给 `ql_ui_input_set_preedit()` |
| 剪贴板 | `CF_UNICODETEXT` ↔ UTF-8 |
| 多窗口 | 每窗口独立 `QLInput` / DIB / `HWND`；消息按 `HWND` 过滤 |
| 空闲等待 | `MsgWaitForMultipleObjectsEx(..., QS_ALLINPUT, MWMO_INPUTAVAILABLE)` |
| 依赖 | 系统库 `user32` / `gdi32` / `imm32` / `dwrite` / `ole32`，零第三方 |
| GPU / 触摸 | 待 W2（D3D11）/ W3（`WM_POINTER`）；`QL_WINDOW_GL` 明确告警并回退 CPU |

## 1. 文件

| 文件 | 作用 |
|---|---|
| `include/qlgl/qldisp_win32.h` | 窗口后端公开 API |
| `src/port/qldisp_win32.c` | 窗口、DIB、消息泵、鼠标/键盘、IME、剪贴板 |
| `src/port/qlinput_win32.h` | VK → `QLKey`、UTF-16 → UTF-8、坐标换算 |
| `src/port/qlclipboard_win32.h` | Win32 剪贴板 set/get |
| `include/qlgl/qlfont_dwrite.h` | DirectWrite 字体后端 API |
| `src/text/qlfont_dwrite.c` | 系统字体匹配、字形度量、光栅化与缓存 |
| `test/port/test_win32.c` | 开窗、出图、输入、缩放、剪贴板验收 |
| `test/text/test_font_dwrite.c` | 系统字体、中文/拉丁字形、文件加载验收 |

编译开关：`QLGL_BUILD_WIN32` / `QLGL_BUILD_DWRITE`（默认 ON）。

## 2. 像素路径

- `CreateDIBSection`（32bpp、`biHeight = -h` 自上而下）的像素内存就是
  `QLDispDriver.framebuffer`，渲染器直接写。
- `flush(area)` 用 `BitBlt` 只推脏矩形；`flush_done` 调 `GdiFlush()`。
- `WM_PAINT` 直接从常驻 DIB 补画，不需要重绘 UI。
- `WM_ERASEBKGND` 返回 1，背景由 DIB 提供。
- `WM_SIZE` 重建 DIB 并置 `resize_pending`；`SIZE_MINIMIZED` 忽略。
- 首帧 `flush` 成功后才 `ShowWindow(SW_SHOW)`，避免白闪。

## 3. 高 DPI

- `SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)`，动态 `GetProcAddress`；
  失败退 `SetProcessDpiAwareness(2)` / `SetProcessDPIAware()`。
- `GetDpiForWindow` → `scale_fx = round(dpi × 64 / 96)`，夹在 1.0~8.0。
- `WM_DPICHANGED` 用系统建议矩形 `SetWindowPos`，更新缩放并置 `resize_pending`。
- 输入坐标在翻译时除 `scale_fx`，界面层只看到 CSS px。

## 4. 输入 / IME / 剪贴板

- 鼠标：`WM_MOUSEMOVE` / 三键 / 滚轮（`dy = -delta / WHEEL_DELTA`）/
  `TrackMouseEvent(TME_LEAVE)`；按下 `SetCapture`。
- 键盘：`WM_KEYDOWN` 映射方向键 / F1~F12 / 字母数字；`WM_CHAR` 产生
  `QL_INPUT_TEXT`，UTF-16 代理对在 `win32_push_char` 拼接。
- IME：
  - `WM_IME_STARTCOMPOSITION` 清 preedit；
  - `WM_IME_COMPOSITION` 的 `GCS_RESULTSTR` 提交文本，`GCS_COMPSTR` 更新
    preedit（`GCS_CURSORPOS` 从 UTF-16 码元换成码点）；
  - `WM_IME_ENDCOMPOSITION` 清 preedit；`WM_IME_CHAR` 忽略（结果串已提交）。
  - `ql_disp_win32_set_ime_spot()` 用 `ClientToScreen` + `ImmSetCandidateWindow`。
- 剪贴板：`OpenClipboard` / `CF_UNICODETEXT`，UTF-8 ↔ UTF-16；
  被别的进程占用时返回失败，界面层下一帧重试。
- 调试：`QLGL_WIN32_TRACE=1` 打印鼠标原始/换算坐标、按键事件。

## 5. 字体：DirectWrite（Windows 默认）

`qlgl_init()` 优先 `ql_font_dwrite_autoload()`：

- `QLGL_FONT` 含路径/扩展名 → 直接打开字体文件；
- 否则当系统家族名；
- 默认候选：`Microsoft YaHei UI` → `Microsoft YaHei` → `Segoe UI` → `Arial`；
- 等宽：`Consolas` → `Cascadia Mono` → `Courier New`；
- DirectWrite 完全不可用时才回退 FreeType。

光栅化：

1. `GetGlyphIndices` 码位 → 字形下标；
2. `GetDesignGlyphMetrics` 得到 design units 下的 advance；
3. `CreateGlyphRunAnalysis(NATURAL_SYMMETRIC, baseline=0,0)`；
4. `CreateAlphaTexture(CLEARTYPE_3x1)` 取 3 个子像素覆盖率，平均成 8bpp；
5. `GetAlphaTextureBounds().left/top` 就是 `ofs_x / ofs_y`（基线坐标）。

注意：`NATURAL_SYMMETRIC + ALIASED_1x1` 实测 bounds 全 0；必须用
`CLEARTYPE_3x1`。`NATURAL_SYMMETRIC` 失败时退 `GDI_CLASSIC`。

缓存与 FreeType 后端同构：`glyphs[]` 按 codepoint 升序，`glyph_bitmaps[]`
每字形一块 8bpp 位图，默认上限 2048 字形。不初始化 COM：
`DWriteCreateFactory` 在未 `CoInitialize` 的线程上也能成功。

已知边界：`@font-face` / 自定义 `font-family` 文本栈仍需要 FreeType；
DirectWrite 负责默认/等宽/文件字体，不做彩色 emoji 回退链。

## 6. CMake

```cmake
option(QLGL_BUILD_WIN32 "构建 Windows Win32 窗口后端（GDI）" ON)
if(WIN32 AND QLGL_BUILD_WIN32)
    target_sources(qlgl PRIVATE src/port/qldisp_win32.c)
    target_compile_definitions(qlgl PUBLIC QLGL_ENABLE_WIN32=1)
    target_link_libraries(qlgl PUBLIC user32 gdi32 imm32)
endif()

option(QLGL_BUILD_DWRITE "构建 Windows DirectWrite 字体后端" ON)
if(WIN32 AND QLGL_BUILD_DWRITE)
    target_sources(qlgl PRIVATE src/text/qlfont_dwrite.c)
    target_compile_definitions(qlgl PUBLIC QLGL_ENABLE_DWRITE=1)
    target_link_libraries(qlgl PUBLIC dwrite ole32)
endif()
```

应用侧：GUI 程序要给 `add_executable` 加 `WIN32`（MinGW 等价于 `-mwindows`，
MSVC 是 `/SUBSYSTEM:WINDOWS`），否则链接出来是控制台子系统，启动时会额外
弹一个黑色 cmd 窗口。本仓库的 `example_*` 与 `52_installed_kit` 已默认这样处理。

构建：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## 7. 验收

- `test_win32`：54 项断言，开窗/尺寸/首帧/像素/脏区/点击/键盘/滚轮/
  代理对/剪贴板/缩放/`WM_PAINT`/关闭。
- `test_font_dwrite`：26 项断言，默认字体、中文/拉丁字形、TrueType/TTC
  文件加载、非法家族/码位。
- Windows 全量 `ctest`：**109/109 通过**（GCC 16.2 / Ninja）。

## 8. 后续

- **W2**：D3D11 GPU 后端，复用 `QLDraw2D` 语义并过 CPU/GPU 像素等价测试；
- **W3**：`WM_POINTER` 触摸/笔；
- **W4**：manifest（DPI/UTF-8）、图标、安装包、ARM64 验证。
