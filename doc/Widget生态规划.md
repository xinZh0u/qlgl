# QLGL Widget 生态规划

> 状态：**规划草案**。Vue/React 兼容**明确不做**；主线是 qlgl 自己的组件/控件生态。
>
> 一句话：**不再追求“能跑 Web 框架”，先把“能像样地写一个应用”这件事补上。**

---

## 1. 为什么转向 Widget 生态

qlgl 现在有：

- HTML/CSS 构建期编译；
- 节点树、布局、绘制、脏区、动画；
- 输入框、下拉框、`<details>`、`<dialog>`、进度条、滚动、媒体等**底层能力**；
- C 回调、命中测试、节点点击绑定。

但还缺一层：

> **用户不写控件内部逻辑，只调用组件 API 就能拼出应用。**

缺这层的后果：

- 一个 Tabs、Dialog、Toast、Form、List 都要用户自己用 HTML/CSS + C 拼；
- 每个项目都会重复造轮子，且行为不一致；
- 复杂控件（表格、树、日期选择、虚拟列表）几乎没人愿意从零写；
- 任何前端框架适配都救不了这件事：没有 DOM 生态，框架适配后仍然要自建组件库。

所以结论是：

> **先把 qlgl Widget Kit 做出来；不把前端框架兼容作为目标。**

---

## 2. 设计原则

1. **纯 C，不引入 JS 引擎/DOM**
   - Widget 是“HTML/CSS 模板 + C 控制器”，不是浏览器组件。
2. **HTML/CSS 负责结构、主题、变体**
   - 继续用构建期编译，不做运行期选择器匹配。
3. **C 负责行为**
   - 状态机、键盘/焦点、校验、事件回调、数据绑定。
4. **无全局状态**
   - 每个实例一个上下文；支持同页多个 Tabs/Dialog/Input。
5. **可裁剪**
   - 每个 Widget 独立源文件/开关；MCU 只链用到的，不用的编掉。
6. **渐进式**
   - 先做“绑定已有 HTML”的模式；再做“运行期创建”的模式。
7. **可测试**
   - 每个 Widget 有示例页、golden、键盘/边界测试。

---

## 3. 两种使用模式

### 3.1 Bind 模式（先做）

HTML 里已经有结构，C 只绑定行为：

```html
<div id="tabs" class="ql-tabs">
  <button class="ql-tabs__tab" data-tab="a">账号</button>
  <button class="ql-tabs__tab" data-tab="b">通知</button>
  <div class="ql-tabs__panel" data-tab="a">...</div>
  <div class="ql-tabs__panel" data-tab="b">...</div>
</div>
```

```c
QLWidgetTabs *tabs = ql_widget_tabs_bind(ui, ql_ui_find_by_id(ui, "tabs"));
ql_widget_tabs_on_change(tabs, on_tab_change, user);
```

优点：

- 不需要运行期建树；
- 和现有 HTML/CSS 编译链完全兼容；
- MCU 也能用（状态放在静态/调用方结构里）。

适合：设置页、表单、导航、静态布局里的控件。

### 3.2 Create 模式（后做）

C 直接创建控件子树：

```c
QLWidgetTabs *tabs = ql_widget_tabs_create(ui, parent);
ql_widget_tabs_add(tabs, "账号", panel_a);
ql_widget_tabs_add(tabs, "通知", panel_b);
```

依赖：

- 运行期节点创建/插入/销毁；
- 运行期样式/class；
- 布局脏标记。

适合：动态列表、运行时弹窗、命令面板、数据驱动的界面。

### 3.3 Template 模式（可选）

构建期把 `<ql-tabs>` 这种自定义标签编译成普通 HTML/CSS + Widget 元数据，运行期只 `bind`。
这条路可以避免运行期解析，但需要改 `qltext`/`qlui`，先不排期。

---

## 4. 目录与包格式

建议每个 Widget 一个目录：

```
widgets/
  kit.css                 # 设计 token、reset、通用类
  button/
    button.h
    button.c
    button.css
    button.html           # 示例/模板
  tabs/
    tabs.h
    tabs.c
    tabs.css
    tabs.html
  dialog/
  toast/
  ...
```

使用方：

```c
#include <qlgl/qlgl.h>
#include <qlgl/widgets/ql_kit.h>

// 链接 qlgl_widgets，样式在构建期和页面 CSS 一起编译
```

CMake 选项建议：

```cmake
QLGL_BUILD_WIDGETS=ON
QLGL_WIDGETS_BUTTON=ON
QLGL_WIDGETS_TABS=ON
...
```

MCU 默认全关；桌面/应用按需打开。不要用一个巨大的 `libqlgl_widgets.a` 把全部控件拖进 MCU。

---

## 5. Widget 的共性设计

### 5.1 实例与内存

- 每个控件一个不透明句柄（如 `QLWidgetTabs *`）；
- 实例状态由**调用方提供**或从 root 的 widget arena 分配；
- 不搞隐藏全局单例；
- 提供 `unbind/destroy`，确保回调、焦点、动画槽都清掉。

```c
QLWidgetTabs *ql_widget_tabs_bind(QLUIRoot *ui, QLUINodeRT *root);
void           ql_widget_tabs_unbind(QLWidgetTabs *tabs);
```

### 5.2 事件与键盘

- 点击先用现有 `ql_ui_set_node_click_cb`；
- 键盘/焦点需要补：
  - Tab/Shift+Tab；
  - Enter/Space 激活；
  - Esc 关闭；
  - 方向键在 Tabs/Menu/List 内移动；
  - focus ring / `:focus-visible` 语义。
- 事件 target/current 需要稳定；Widget 不直接依赖 `ui->nodes[i]`。

### 5.3 状态与样式

控件状态分两类：

| 状态 | 例子 | 现有能力 |
|---|---|---|
| CSS 状态 | hover / active / focus / disabled / checked | 已有 |
| Widget 状态 | tab selected、menu open、toast visible、form error | 需要运行期 class/样式变体 |

所以 Widget 生态和核心能力是互相牵引的：

- 能靠 `:checked` / `<details>` / `:disabled` 表达的，先做；
- 需要 `.is-active` / `.is-open` / `.is-error` 的，必须先补**运行期 class 或通用状态样式变体**；
- 不能靠每个 Widget 自己拷 420B `QLUIStyle` 绕过去。

### 5.4 主题

- `kit.css` 里定义设计 token：

```css
:root {
  --ql-color-bg: #ffffff;
  --ql-color-fg: #1f2328;
  --ql-color-primary: #0969da;
  --ql-radius: 6px;
  --ql-space: 8px;
}
```

- 现有 CSS 变量是**构建期**替换；所以主题包可以是多份 CSS/多份 doc；
- 运行期主题切换（light/dark）需要：
  - 多份编译好的主题文档切换，或
  - 运行期 token 表 + 重新选样式。
- 先做“构建期主题包”（light/dark/高对比），运行期切换作为后续。

### 5.5 图标

- 优先 SVG（现有 ThorVG/PlutoSVG 后端）；
- 图标作为资源注册，或构建期栅格化；
- 提供 `ql_icon_*` 名称表，避免每个应用自己管路径。

### 5.6 可访问性/语义

qlgl 目前没有 AT-SPI/ARIA。Widget 层先保证：

- 键盘可达；
- 焦点顺序合理；
- `disabled` / `checked` / `open` 状态正确；
- 预留 `role`/`aria-*` 元数据字段，等未来无障碍后端接。

---

## 6. Widget 路线图

### M0：核心使能（与 Widget 并行）

> 2026-11 进度：1 的“状态位”子集、2、3 已落地（`ql_ui_node_set_state` /
> `ql_ui_set_text_copy` / `ql_ui_set_node_key_cb` / `ql_ui_node_set_hidden`），
> 通用 `set_class()` 明确不做；4 仍未做。

1. 运行期 class / 通用状态样式变体（Tabs/Menu/Toast 必需）；
2. 文本复制/所有权（Widget 内容经常变）；
3. 焦点/键盘事件；
4. 运行期建删（动态列表/弹窗）；
5. 布局脏标记 + 按需测量（Popover/Tooltip 定位）。

> 2026-12 进度：4 已落地核心 `ql_ui_node_create/destroy/move`（预留槽位、
> 节点地址稳定、`test_dynamic` 75 项）；List/Table 的 refresh 与祖先 Widget
> 安全清理仍待补。5 的 `layout_dirty` 已有，按需测量未做。

M0 不一定要全部做完才开始，但 M1 的控件要按依赖选择。

### M1：最小可用 Kit（先 8–12 个）

> 2026-12 进度：33 个控件都有包（M1 25 + M2 的 Tree / DatePicker /
> TimePicker / Popover / CommandPalette / VirtualList / ImageViewer /
> FormView；VirtualList 是窗口池版）。
> 验收：`test/golden/kit` 已有每控件 light/dark 基线（50 张）；Checkbox /
> Radio / IconButton / List 的键盘路径已补进 `test_kit`；MCU 最小子集体积
> 已实测（Cortex-M4，`-O2`，动态建删关闭）：Button/Input/Checkbox 为
> **79,344 B** text，33 控件全量为 **118,544 B**，多 30 个控件 **+39,200 B**；入口是
> `test/mcu/build.sh kit` / `kit-full`。

优先做“几乎每个应用都用”的：

1. Button / IconButton
2. Checkbox / Radio / Switch
3. Input / Textarea
4. Select
5. Tabs
6. Dialog / Modal
7. Toast
8. Card / Badge / Divider
9. List / ListItem
10. Progress / Spinner
11. Tooltip
12. FormField（label + help + error）

验收：

- 一个“设置页”示例只用 Kit 拼出来；
- 每个控件有 golden、键盘操作、禁用/错误态；
- 多实例、无全局状态；
- MCU 只开 Button/Input/Checkbox 时体积可控。

### M2：复杂控件

- ~~Menu~~ / ~~Accordion~~ / ~~Table（选择子集）~~ / ~~Pagination~~ /
  ~~Slider~~ / ~~Stepper~~（已有包）
- ~~Tree~~ / ~~DatePicker~~ / ~~TimePicker~~ / ~~Popover~~ /
  ~~CommandPalette~~ / ~~VirtualList（窗口池）~~ / ~~ImageViewer~~ /
  ~~Form 校验~~（已有包；VirtualList 的滚轮虚拟化待 core scroll 回调）
- 仍缺：DatePicker + TimePicker 合一的弹层、真正的滚轮 VirtualList、
  Form model/binding 框架

### M3：生态

- ~~Widget Gallery~~（所有控件的可交互示例）
- 主题包：light/dark 已落地；高对比/品牌色可在此基础上扩展
- 图标库：`share/qlgl/icons/`（14 个单色 SVG）
- 文档站：教程 29–34 + manifest 参考；每控件 API 页仍可细化
- 测试基线：M1 golden + 键盘 + 边界；M2 行为测试已补
- 版本/兼容策略：ABI 字符串 + manifest api 字段；弃用策略待写
- ~~第三方 Widget 接入规范~~（教程 30/32 + 安装导出）

---

## 7. API 风格建议

### 7.1 命名

统一 `ql_widget_<name>_*`：

```c
QLWidgetTabs *ql_widget_tabs_bind(QLUIRoot *ui, QLUINodeRT *root);
QLErr          ql_widget_tabs_select(QLWidgetTabs *tabs, uint16_t index);
uint16_t       ql_widget_tabs_selected(const QLWidgetTabs *tabs);
void           ql_widget_tabs_on_change(QLWidgetTabs *tabs,
                                        ql_widget_tabs_cb cb, void *user);
```

不要把控件 API 塞进 `ql_ui_*` 核心命名空间；Widget 是上层库。

### 7.2 错误与生命周期

- `bind` 失败返回 NULL，错误用 `ql_widget_last_error()` 或 `QLErr`；
- `unbind` 幂等；
- 回调里允许销毁控件？文档要明确；建议排队/延迟销毁，避免 use-after-free；
- 多实例不共享可变全局。

### 7.3 数据与文本

- `set_text` 用复制版（Widget 的字符串生命周期由 Widget/root 管）；
- 列表/表格由调用方提供数组 + 回调，不强制动态分配；
- 大数据用虚拟列表，不一次性建满节点。

---

## 8. 和核心架构的关系

Widget 不是“再写一个 UI 框架”，而是核心之上的**行为层 + 样式层**：

```
应用
  └─ Widget Kit（Tabs/Dialog/Form/...）
       └─ qlgl core（节点树、布局、绘制、输入、动画）
```

需要核心补的（按优先级）：

1. 运行期 class/状态样式（M0）；
2. 文本复制、焦点/键盘（M0/M1）；
3. 运行期建删（M2 动态控件）；
4. 布局脏标记/测量（M2 浮层）；
5. 稳定句柄（已完成 P0 第一步）。

**不要**为了 Widget 把 DOM、CSSOM、JS 引擎塞进核心。

---

## 9. 第一个里程碑怎么开工

### Step 1：定 Kit 规范

- `ql-kit.css` token 命名；
- Widget 目录/头文件/CMake 规范；
- 每个控件的状态表（default/hover/active/focus/disabled/error/selected/open）；
- 键盘交互表；
- golden/示例规范。

> 2026-11 进度：Step 1 的 manifest 规范已定，`tools/qlwidget/qlwidget.py`
> 能从 `manifest.json` 生成 C 表；Step 2 的 Button / Switch / Tabs 已落地
> （`widgets/` + `example/47_widget_kit`）。

### Step 2：做 3 个样板控件

建议先做：

1. **Button**（最简单，验证 API/主题/状态）
2. **Checkbox/Switch**（验证 `:checked`/状态样式）
3. **Tabs**（验证运行期 class 或状态变体，这是第一个真正的 Widget）

三个都跑通后，再批量做 Input/Select/Dialog/Toast。

### Step 3：设置页示例

用 Kit 拼一个完整页面：

- Tabs + Form + Input + Select + Switch + Dialog + Toast
- 所有交互只用 Widget API
- 作为文档首页和 golden 基线

### Step 4：再决定动态能力

如果 Tabs/Dialog 用 Bind 模式足够，就先不急着做运行期建树；
等 Table/Virtual List/Command Palette 真正需要时，再开 P2 运行期树。

---

## 10. 结论

- **Widget 生态是主线**：先让用户能像样地拼应用，再谈框架适配。
- 先做 Bind 模式 + 8–12 个基础控件；用 Tabs 验证运行期 class/状态样式这条关键路径。
- 每个控件都要有示例、golden、键盘/边界测试；否则会变成“看起来有，实际不能用”的控件堆。

---

## 11. 第三方生态：源码 Catalog（明确不做包管理）

> **2026-11 最终决策：qlgl 完全不做包管理器。**
>
> 不做依赖求解、不做二进制包、不做 apt/rpm/pacman 的 Widget 包、
> 不做运行期插件。只维护一个**第三方 Widget 源码目录**，顶多配一个
> CLI/GUI 客户端帮开发者下载源码。

### 11.1 做什么

- 一个开源网站 / 静态站点，列出第三方 Widget；
- 一份 `index.json`：包名、仓库、版本、契约、许可证、平台、构建方式；
- 每个条目直接链到源码仓库；
- 可选一个 CLI/GUI 客户端：
  - 搜索、下载源码；
  - 校验 hash；
  - 生成 CMake `FetchContent` 片段；
  - 不做依赖求解、不装二进制、不维护系统包。

开发者使用：

```sh
git clone https://github.com/acme/qlgl-viewpager
```

或：

```cmake
FetchContent_Declare(qlx_viewpager
    GIT_REPOSITORY https://github.com/acme/qlgl-viewpager
    GIT_TAG v1.0.0)
FetchContent_MakeAvailable(qlx_viewpager)
```

### 11.2 明确不做

| 不做 | 原因 |
|---|---|
| 包管理器/依赖求解器 | 维护成本、平台矩阵、安全审核都是独立产品 |
| 二进制 Widget 仓库 | qlgl ABI 未冻结，跨平台二进制很难长期兼容 |
| apt/rpm/pacman 的 Widget 包 | 由发行版自行决定；不是 qlgl 的路线 |
| soname/ABI 运行时兼容层 | 源码随应用构建，不需要 |
| 运行期插件/`dlopen` | 与构建期 HTML/CSS、静态裁剪冲突 |
| 自动“装完多一个控件” | qlgl 的界面是构建期编译的，装包不会改已编译的 `.qlui` |

如果第三方自己发布 `.so`，那是它的自由；官方 Catalog 不托管、不承诺 ABI，
也不把它作为推荐路径。

### 11.3 源码包格式

```
widgets/viewpager/
  manifest.json
  viewpager.html
  viewpager.css
  viewpager.c          # 可选：行为
  example/
  test/
```

### 11.4 索引条目

```json
{
  "id": "qlx.acme.viewpager",
  "name": "ViewPager",
  "repo": "https://github.com/acme/qlgl-viewpager",
  "versions": ["1.0.0"],
  "contract": "viewpager@1",
  "qlgl": ">=0.1",
  "license": "MIT",
  "platforms": ["linux", "windows", "macos", "android", "ios"],
  "build": "cmake",
  "manifest": "manifest.json",
  "screenshots": ["docs/viewpager.png"]
}
```

### 11.5 提交流程

1. 第三方仓库里放 manifest、模板、CSS、可选 C 行为、示例、测试；
2. 向 Catalog 仓库提 PR，加一条 `index.json`；
3. CI 校验：
   - manifest schema；
   - Linux 上能否构建；
   - 示例能否编译；
   - 契约测试；
   - 许可证/命名空间；
4. 合并后网站自动生成展示页。

### 11.6 各平台怎么用

| 平台 | 方式 |
|---|---|
| **Linux** | 系统包管理装 qlgl/系统依赖；Widget 从 Catalog 拉源码，随应用构建 |
| **Windows** | 源码/vendor + CMake/MSVC，静态链接 |
| **macOS** | 源码/vendor + CMake/Clang，静态链接 |
| **Android** | 源码 + NDK/CMake，静态链接进 `.so` |
| **iOS** | 源码 + Xcode/CMake，静态链接 |

对非 Linux 平台，推荐默认**静态链接 Widget**：

- 没有 widget `.so` / soname / ABI 问题；
- 不需要运行时依赖补全；
- 只需要 qlgl core 和平台依赖（EGL/音频/字体等）。

发行版如果愿意自己把某个 Widget 打成系统包，那是发行版行为；
qlgl 不提供、不维护这套包。

### 11.7 为什么不做包管理

- 包管理器是独立产品：依赖求解、镜像、签名、审核、跨平台构建矩阵；
- qlgl 还没冻结 ABI，二进制包会频繁失效；
- Widget 很小，源码 vendor 成本低；
- 静态链接对 MCU/移动端更自然；
- 生态早期，包管理器只会增加维护负担，不会带来等价收益。

### 11.8 以后也不扩展成包管理器

Catalog 的边界保持为：

> **源码索引 + 可选下载客户端。**

以后即使加功能，也只加：

- 搜索/分类；
- hash 校验；
- 生成 CMake 片段；
- 版本/契约标记；
- 示例截图。

不加入依赖求解、二进制缓存、系统包管理、运行期插件。

---

## 12. 与其它文档的关系

- 现有控件能力：[HTML5 标签覆盖与裁剪](./手册/ui/HTML5标签覆盖与裁剪.md)、[CSS3 覆盖与裁剪](./手册/ui/CSS3覆盖与裁剪.md)
- 与 Web 的边界：[10_vs_web](tutorial/10_vs_web.md)、[Web兼容设计](./Web兼容设计.md)
- Widget 统一契约：[Widget统一契约](./Widget统一契约.md)
- 跨端一致性：[跨端一致性](./跨端一致性.md)
- 开发排期：[开发规划](./开发规划.md)
