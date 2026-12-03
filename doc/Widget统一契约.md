# QLGL Widget 统一契约

> 状态：**W1–W3 已落地（2026-11）**。
> 运行时：`include/qlgl/qlwidget.h` / `src/widget/qlwidget.c`；
> manifest 生成器：`tools/qlwidget/qlwidget.py`；
> 官方 Kit：`widgets/`（33 个控件）。
> typed wrapper：`qlwidget.py` 生成 `<c_name>_api.h`，qlkit 安装到
> `<prefix>/include/qlgl/widgets/`。
>
> 目标：官方 Widget 和第三方 Widget **不分成两套 API**；所有 Widget 共用
> 一个运行时、一套 manifest、一套生命周期。官方只是“第一方 Widget 包”，
> 不是特殊 API 层。

---

## 0. 当前实现（W1）

已经能用的：

```c
QLErr  ql_widget_register(const QLWidgetBehavior *b);   /* 包注册，幂等 */
QLWidget *ql_widget_bind(ui, "node-id");                /* 按 id */
QLWidget *ql_widget_bind_capability(ui, "viewpager");   /* 按能力名 */

ql_widget_set_int / set_bool / set_text
ql_widget_get_int / get_bool / get_text
ql_widget_on(w, "change", cb, user)                     /* 应用订阅 */
ql_widget_emit(w, "change", data)                       /* 行为 → 应用 */
ql_widget_destroy(w) / ql_widget_reset()
```

已经定死的语义：

| 项 | 约定 |
|---|---|
| 类型识别 | 模板根节点 class == `manifest.host_class`（缺省用 `implements`） |
| 实例 | **一个节点只允许一个活动实例**，重复 bind 返回 NULL |
| 属性 | 名字/类型按 manifest 校验，拼错 → `QL_ERR_INVAL` |
| 事件 | `on()` 只接受 manifest 里声明过的事件；`emit()` 不限制 |
| 文本 | 借用，行为模块要保留必须自己拷贝 |
| ABI | `QL_WIDGET_ABI` + `qlgl-widget-abi-1`；不匹配拒绝注册 |
| 内存 | 全部走 `ql_mem_*`；销毁后 `bytes_live` 归零 |
| 顺序 | 先 `ql_widget_destroy()`，再 `ql_ui_free()`；`qlgl_shutdown()` 不代劳 |
| 配置 | `QL_FEAT_UI_WIDGET`（默认 1；MCU 构建显式关掉） |

W2 补上的 core 能力（Widget 行为直接可用，不经过 manifest）：

```c
ql_ui_node_set_state(ui, node, QL_UI_STATE_CHECKED, 1);   /* :checked 变体 */
ql_ui_node_set_state(ui, node, QL_UI_STATE_DISABLED, 1);  /* :disabled + 清焦点 */
ql_ui_node_set_hidden(ui, node, 1);                       /* display:none + 重排 */
ql_ui_set_text_copy(ui, node, "动态文本");                 /* root 拥有字符串 */
ql_ui_set_node_key_cb(ui, node, cb, user);                /* 焦点→父链，返回 1 消费 */
```

- 只做**有构建期变体**的状态（checked / disabled），不做通用 `set_class()`；
- 按键从**焦点节点**向父链冒泡；内置 Esc 关浮层排在 Widget 之前；
- `set_hidden` 不要和 `<details>` / `<dialog>` 抢同一个节点（它们共用隐藏指针）；
- 文本拷贝由 root 释放；节点改回 `set_text()` 时会先释放旧拷贝。

W3 官方 Kit（`widgets/ql_kit.*`，第一方包，不是 core）：

| 包 | 模板 class | props | events |
|---|---|---|---|
| `ql.button` | `ql-button` | `label` / `disabled` | `click` |
| `ql.switch` | `ql-switch`（+ `ql-switch-knob`） | `checked` / `disabled` | `change` |
| `ql.tabs` | `ql-tabs`（+ `ql-tab` / `ql-panel`） | `selected` | `change` |
| `ql.input` | `ql-input`（+ `ql-input-control`） | `value` / `disabled` | `change` |
| `ql.select` | `ql-select`（+ `ql-select-control`） | `selected` / `disabled` | `change` |
| `ql.formfield` | `ql-form-field`（+ label/help/error） | `label` / `help` / `error` | — |
| `ql.dialog` | `ql-dialog`（+ `ql-dialog-title`） | `open` / `title` | `change` |
| `ql.toast` | `ql-toast`（+ `ql-toast-text`） | `text` / `open` | `dismiss` |
| `ql.accordion` | `ql-accordion`（+ head / body） | `open` | `change` |
| `ql.stepper` | `ql-stepper`（+ dec / inc / value） | `value` / `min` / `max` | `change` |
| `ql.pagination` | `ql-pagination`（+ `ql-page` / prev / next） | `page` | `change` |
| `ql.table` | `ql-table`（行加 `ql-row`） | `selected` | `change` / `activate` |
| `ql.menu` | `ql-menu`（button / list / item） | `open` / `selected` | `select` / `change` |
| `ql.slider` | `ql-slider`（+ `ql-slider-fill`） | `value` / `min` / `max` | `change` |
| `ql.checkbox` | `ql-checkbox`（+ box / label） | `checked` / `disabled` / `label` | `change` |
| `ql.radio` | `ql-radio`（组用 `ql-radio-group`） | `checked` / `disabled` | `change` |
| `ql.textarea` | `ql-textarea` | `value` / `disabled` | `change` |
| `ql.iconbutton` | `ql-icon-button` | `label` / `disabled` | `click` |
| `ql.list` | `ql-list`（+ `ql-list-item`） | `selected` | `change` / `activate` |
| `ql.progress` | `ql-progress`（+ `<progress>`） | `value` / `max` | — |
| `ql.tooltip` | `ql-tooltip`（+ `ql-tooltip-content`） | `text` / `open` | — |
| `ql.card` / `ql.badge` / `ql.divider` / `ql.spinner` | 同名 class | — | — |

示例：`example/47_widget_kit`；教程：`doc/tutorial/29_widget_kit.md`；
契约测试：`test/kit/test_kit.c`。第三方包仍走同样的 `ql_widget_bind`。

还没做：

- slot 的运行期组合（manifest 里有字段，运行时还没消费）；
- typed wrapper 生成；
- 官方 Widget（Button / Switch / Tabs…）；
- **运行期建删**（动态列表 / ViewPager 的 pages slot 需要；Tabs 用 `set_hidden` 可以先不做）。

---

## 1. 结论

不做：

```
官方 API：ql_widget_tabs_* / ql_widget_dialog_* / ...
第三方 API：acme_viewpager_* / ...
```

而是：

```
            应用
              │
     ql_widget_bind / set / on
     或 manifest 生成的 typed wrapper
              │
       QLWidget Runtime
              │
   HTML 模板 + CSS + C 行为 + manifest
              │
          QLGL core
```

三条规则：

1. **一个 Widget 运行时**：所有 Widget 都返回 `QLWidget *`，生命周期一致；
2. **一个包规范**：官方/第三方都发布 HTML/CSS/manifest/可选 C 行为；
3. **typed wrapper 由 manifest 生成**，不手写第二套 API。

---

## 2. Widget 包的形态

```
widgets/viewpager/
  viewpager.html       # 结构模板
  viewpager.css        # 样式（ql- / qlx- 命名空间）
  viewpager.c          # 可选：行为
  manifest.json        # id / props / events / slots / requires
```

### 2.1 三种 Widget

| 类型 | 例子 | 需要 C 行为？ |
|---|---|---|
| 静态展示 | Button / Card / Badge / Divider / Tag | 不需要，模板 + CSS 即可 |
| 交互控件 | Tabs / Dialog / Toast / Select / ViewPager | 需要 |
| 数据控件 | List / Table / Tree / VirtualList | 需要 + model |

> 模板负责“长什么样”，C 负责“怎么动”。
> 纯模板不能实现 Tabs 的键盘切换、Dialog 的焦点陷阱、ViewPager 的滑动手势。

---

## 3. manifest 与生成器

manifest.json 是包的**唯一事实来源**：构建期由
`tools/qlwidget/qlwidget.py` 校验并生成 C 表，不再手写 `QLWidgetManifest`。

### 3.1 字段

```json
{
  "id": "qlx.acme.viewpager",
  "name": "ViewPager",
  "version": "1.0.0",
  "api": "qlgl-widget-abi-1",
  "implements": "viewpager",
  "host_class": "qlx-viewpager",
  "c_name": "qlx_acme_viewpager",
  "behavior": "qlx_acme_viewpager_behavior",
  "props": [
    { "name": "page", "type": "int" },
    { "name": "loop", "type": "bool" },
    { "name": "title", "type": "text" }
  ],
  "events": ["change", { "name": "open" }],
  "slots": [{ "name": "pages", "required": true }]
}
```

| 字段 | 必填 | 说明 |
|---|---|---|
| `id` | ✅ | 反向域名；官方保留 `ql.`，第三方用 `qlx.<vendor>.` |
| `name` / `version` | ✅ | 展示名与包版本 |
| `api` | ✅ | 必须等于 `qlgl-widget-abi-1` |
| `implements` | ✅ | 能力名（`viewpager` / `tabs` / `dialog`） |
| `host_class` | | 模板根节点的 class；缺省用 `implements` |
| `c_name` | | C 符号前缀；缺省由 id 推导 |
| `behavior` | | 行为符号；缺省 = 模板型包，生成空行为对象 |
| `props` | | `int` / `bool` / `text` |
| `events` | | 字符串或 `{ "name": ... }` |
| `slots` | | `{ "name": ..., "required": bool }` |

暂未进生成器的字段（`html` / `css` / `default` / `requires`）先不要写：
生成器会按“未知字段”直接报错。模板仍由应用构建期编入
（`ql_ui_load_html_file()` 或 qltext）。

### 3.2 生成什么

```bash
python3 tools/qlwidget/qlwidget.py check    widgets/button.json
python3 tools/qlwidget/qlwidget.py manifest widgets/button.json --out build/
```

生成：

- `<stem>_manifest.h`：`<c_name>_manifest`、`<c_name>_register()`、
  行为符号声明（模板型包则声明生成的行为对象）；
- `<stem>_manifest.c`：props / events / slots 静态表 + manifest；
- `register()` 只做 `ql_widget_register()`，和手写注册完全等价。

CMake：

```cmake
ql_widget_package(qlx_viewpager
    MANIFESTS viewpager/manifest.json
    SOURCES   viewpager/viewpager.c)
target_link_libraries(app PRIVATE qlx_viewpager)
```

官方 Kit 已经走这条路：`widgets/{button,switch,tabs}.json` →
`build/*_manifest.c`，`widgets/ql_kit.c` 只保留行为。

第三方包通常把清单命名为 `manifest.json`：生成器默认用**所在目录名**
作为输出前缀（`rating/` → `rating_manifest.c`），也可以用 `--name` 覆盖。
完整示例见 `example/50_third_party_widget` 和教程 30。

安装后 `qlwidget.py` 位于 `<prefix>/share/qlgl/tools/`，`ql_widget_package()`
由 `qlglConfig.cmake` 自动带入；源码树外的工程只需 `find_package(qlgl)`。
见教程 32 与 `example/52_installed_kit`。

### 3.3 一个行为模块长什么样

```c
static void *vp_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node);
static void  vp_destroy(QLWidget *w, void *state);
static QLErr vp_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                    const QLWidgetValue *value);
static QLErr vp_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                    QLWidgetValue *out);

const QLWidgetBehavior qlx_acme_viewpager_behavior = {
    .abi      = QL_WIDGET_ABI,
    .manifest = &qlx_acme_viewpager_manifest,
    .create   = vp_create,
    .destroy  = vp_destroy,
    .set_prop = vp_set,
    .get_prop = vp_get,
};
```

规则：

- `implements` 是能力名，`behavior` 是实现符号，二者都唯一；
- 模板只提供结构，行为只通过 `QLWidget` 的 `set/on/emit` 与外界交互；
- 链接期解析符号，不做运行期 `dlopen`；
- 没有 `behavior` = 纯模板 Widget（Button/Card/Badge 也可以这样写）。

### 3.4 明确失败

生成器直接报错，不生成半对的文件：

- 未知字段 / 重复 JSON 字段；
- `api` 不是 `qlgl-widget-abi-1`；
- prop 类型不是 `int` / `bool` / `text`；
- props / events / slots 重名；
- `id` / `implements` / `host_class` / `c_name` 不合法。

CTest 里有正反样例：`test_widget_manifest_ok` 与
`test_widget_manifest_bad_*`。

---

## 4. 通用运行时 API

```c
typedef struct QLWidget QLWidget;

QLWidget *ql_widget_bind(QLUIRoot *ui, const char *id);
QLWidget *ql_widget_bind_capability(QLUIRoot *ui, const char *implements);

QLErr ql_widget_set_int(QLWidget *w, const char *prop, int value);
QLErr ql_widget_set_bool(QLWidget *w, const char *prop, int value);
QLErr ql_widget_set_text(QLWidget *w, const char *prop, const char *value);
QLErr ql_widget_get_int(QLWidget *w, const char *prop, int *out);

QLErr ql_widget_on(QLWidget *w, const char *event,
                   ql_widget_event_cb cb, void *user);

void  ql_widget_destroy(QLWidget *w);
```

规则：

- `ql_widget_bind()` 按 `id` 或 manifest 名找包；
- 属性/事件名来自 manifest；拼错由 manifest 校验 + 生成器挡；
- 每个实例独立，无全局状态；
- 销毁走统一生命周期，行为模块不需要自己发明 `destroy`。

---

## 5. 生成式 typed wrapper

如果不想写字符串属性，构建工具从 manifest 生成：

```c
/* 生成物，不手写（<c_name>_api.h） */
typedef QLWidget qlx_viewpager_t;

static inline qlx_viewpager_t *qlx_viewpager_bind(QLUIRoot *ui, const char *id);
static inline QLErr qlx_viewpager_set_page(qlx_viewpager_t *w, int page);
static inline QLErr qlx_viewpager_get_page(qlx_viewpager_t *w, int *out);
static inline QLErr qlx_viewpager_on_change(qlx_viewpager_t *w,
                                            ql_widget_event_cb cb, void *user);
```

注意：

- wrapper 只是 `QLWidget *` 的薄封装；
- 底层生命周期、事件、属性仍走统一运行时；
- 官方和第三方用同一个生成器，所以风格一致；
- 复杂控件可以额外暴露扩展函数，但仍返回/接受统一句柄。

---

## 6. 官方和第三方怎么共存

### 6.1 先按能力名，而不是按“谁写的”

```c
/* 不关心是官方还是第三方，只要实现了 viewpager */
QLWidget *vp = ql_widget_bind_capability(ui, "viewpager");
```

具体实现由 manifest 解析决定：

```
ql.viewpager          （官方）
qlx.acme.viewpager    （第三方）
```

两者都写：

```json
"implements": "viewpager"
```

### 6.2 想指定实现时

```c
QLWidget *vp = ql_widget_bind(ui, "qlx.acme.viewpager");
```

应用只改 id，不改属性/事件代码。

### 6.3 官方后来补上 ViewPager

- 官方包：`ql.viewpager`，`implements: viewpager`；
- 第三方包：`qlx.acme.viewpager`，`implements: viewpager`；
- 两者可以共存；
- 应用切换到官方 id 即可；
- 第三方包可标 `alias_of: ql.viewpager`，方便迁移；
- 因为底层都是 `QLWidget`，业务代码不需要换一套 API。

### 6.4 能力接口 vs 扩展属性

- `implements` 定义**最小公共接口**（page/count/change）；
- 实现可以有额外 props/events，用通用 `ql_widget_set` 访问；
- 生成器可以只生成公共接口的 typed wrapper，扩展部分保留字符串 API；
- 不要求所有实现完全同构，但公共部分必须一致。

### 6.5 组合示例：第三方 ViewPager + 官方 Grid

这是统一契约最典型的价值：**两个包来自不同作者，但通过 slot 直接组合。**

```
第三方 ViewPager
  implements: viewpager
  slots: pages
        │
        ├─ 官方 Grid（page1）
        │    implements: grid
        │    slots: items
        ├─ 官方 Grid（page2）
        └─ 官方 Grid（page3）
```

HTML 组合：

```html
<div data-widget="qlx.acme.viewpager" data-widget-id="home">
  <section class="page" data-slot="pages">
    <div data-widget="ql.grid" data-widget-id="grid1"></div>
  </section>
  <section class="page" data-slot="pages">
    <div data-widget="ql.grid" data-widget-id="grid2"></div>
  </section>
</div>
```

或者命令式：

```c
QLWidget *pager = ql_widget_bind(ui, "home");
QLWidget *grid1 = ql_widget_bind(ui, "grid1");
QLWidget *grid2 = ql_widget_bind(ui, "grid2");

ql_widget_set_int(grid1, "columns", 4);
ql_widget_set_int(grid1, "rows", 6);
```

组合规则：

- ViewPager 只管理“页容器、当前页、横向滑动”；
- Grid 只管理“列/行、图标、点击”；
- ViewPager 不关心 Grid 是官方还是第三方；
- Grid 不关心自己位于哪个 Page；
- `page` 是 ViewPager 的 slot，Grid 是 page 的内容；
- 删除 page 时，runtime 负责销毁其中的 Grid 实例；
- 事件先给 Grid/图标，ViewPager 只处理未被子控件消费的横向手势。

手势边界：

| 手势 | 归属 |
|---|---|
| 横向滑动 | ViewPager |
| 纵向滚动 | Grid（如果 Grid 可滚动） |
| 点击图标 | Grid / 图标 Widget |
| 长按拖动排序 | Grid/桌面编辑器，不属于 ViewPager |

简单版本建议：

- Grid 固定 4×6，不纵向滚动；
- ViewPager 只处理横向；
- 这样完全不会打架。

关键点：

> **组合不是“ViewPager 调 Grid API”，而是“ViewPager 的 slot 里放一个 Grid Widget”。**
>
> 第三方和官方只要各自遵守 manifest/slot/lifecycle，就能拼起来。

---

## 7. core 必须提供什么

第三方 Widget 写不出来，通常不是“缺 Widget API”，而是 core 缺能力：

- 运行期节点创建/插入/删除；
- class/state 样式；
- 文本复制/所有权；
- 指针/触摸/键盘/焦点/IME；
- 滚动；
- 布局脏标记/测量；
- 图层/裁剪。

这些是 **core 能力**，不是某个 Widget 的私有 API。
core 不提供，第三方就无法实现 ViewPager；提供了，大家都能按统一契约实现。

---

## 8. 分发：源码 Catalog，不做包管理

> **明确：qlgl 不做包管理器。**
>
> 不做依赖求解、不托管二进制 Widget、不做 apt/rpm/pacman 的 Widget 包、
> 不做运行期插件。只维护第三方 Widget 的**源码索引**，顶多配一个 CLI/GUI
> 帮开发者下载源码。

### 8.1 包格式

```
widgets/viewpager/
  manifest.json
  viewpager.html
  viewpager.css
  viewpager.c          # 可选：行为
  example/
  test/
```

应用直接 vendor 源码：

```cmake
FetchContent_Declare(qlx_viewpager
    GIT_REPOSITORY https://github.com/acme/qlgl-viewpager
    GIT_TAG v1.0.0)
FetchContent_MakeAvailable(qlx_viewpager)
target_link_libraries(app PRIVATE qlx_viewpager)
```

HTML/CSS 由应用构建期和页面一起编译；可选 C 行为静态链接。

### 8.2 Catalog 条目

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
  "manifest": "manifest.json"
}
```

### 8.3 各平台

| 平台 | 方式 |
|---|---|
| **Linux** | 系统包管理装 qlgl/系统依赖；Widget 源码随应用构建 |
| **Windows** | 源码/vendor + CMake/MSVC，静态链接 |
| **macOS** | 源码/vendor + CMake/Clang，静态链接 |
| **Android** | 源码 + NDK/CMake，静态链接进 `.so` |
| **iOS** | 源码 + Xcode/CMake，静态链接 |

### 8.4 不做什么

- 不做包管理器/依赖求解器；
- 不托管二进制 Widget；
- 不做 apt/rpm/pacman 的 Widget 包；
- 不做 soname/ABI 运行时兼容层；
- 不做运行期插件/`dlopen`；
- 不承诺“apt 装完旧应用多一个控件”。

第三方如果自己发布 `.so`，是它自己的分发方式；官方 Catalog 不托管、
不承诺 ABI，也不把它作为推荐路径。

### 8.5 可选下载客户端

CLI/GUI 只做：

- 搜索 Catalog；
- 下载源码；
- 校验 hash；
- 生成 CMake 片段；
- 打印构建说明。

不装二进制、不解析依赖、不修改系统包。

---

## 9. 语言绑定：第三方不需要做语言封装

> **第三方 Widget 包不需要为每种语言手写 wrapper。**
>
> Widget 包只对 **C ABI + manifest** 负责；语言封装是官方语言绑定/生成器的责任。

### 9.1 分工

| 角色 | 负责什么 |
|---|---|
| **第三方 Widget 包** | HTML/CSS + manifest + 可选 C 行为，导出**一个** behavior 符号 |
| **官方语言绑定** | 通用 `QLWidget` 运行时、manifest 注册表、回调/字符串/值桥接 |
| **生成器** | 从 manifest 生成 typed wrapper（可选） |
| **应用** | 用通用 API 或生成 API |

第三方**不需要**提供：

- `viewpager.py`
- `viewpager.rs`
- `ViewPager.cs`
- `ViewPager.swift`

否则就是“每个 Widget × 每种语言”的 N×M 维护，统一契约就退化了。

### 9.2 语言绑定必须暴露的通用面

每种官方绑定至少要有：

```text
widget.bind(id | capability)
widget.set_int / set_bool / set_text / get_*
widget.on(event, callback)
widget.destroy()
widget.list() / widget.manifest(id)
```

还要处理：

- `QLWidget *` → 语言对象映射；
- 回调闭包保活（GC/引用计数）；
- `QLValue` 类型映射；
- UTF-8 字符串所有权；
- 同线程/重入规则；
- 错误码 → 异常/Result；
- ABI 版本检查。

只要这层在，第三方 Widget 自动可用：

```python
w = qlgl.widget.bind("qlx.acme.viewpager")
w.set_int("page", 2)
w.on("change", cb)
```

```rust
let w = qlgl::widget::bind("qlx.acme.viewpager")?;
w.set_int("page", 2)?;
w.on("change", cb);
```

### 9.3 typed wrapper 是生成物

想要更顺手的 API，可以构建期从 manifest 生成：

```python
vp = qlgl.widgets.qlx_acme_viewpager.bind(ui, "vp")
vp.set_page(2)
vp.on_change(cb)
```

这是生成器产物，不是第三方手写维护的。
官方 Widget 和第三方 Widget 用同一个生成器、同一份 manifest。

### 9.4 什么情况下才需要额外封装

| 情况 | 是否需要语言封装 |
|---|---|
| 纯模板 Widget（Button/Card/Badge） | ❌ 不需要，连 C 行为都没有 |
| 标准 C 行为 Widget（ViewPager/Grid） | ❌ 不需要，通用运行时 + manifest |
| 想要某语言的 typed API | ⚠️ 可选，生成器生成 |
| Widget 行为本身用 Python/JS 写 | ✅ 需要额外导出 C ABI，但这偏离 C 行为契约 |
| 语言绑定没有暴露通用 `QLWidget` | ✅ 这是绑定缺陷，应该修绑定，而不是让每个 Widget 补 wrapper |

### 9.5 和 GTK 的类比

GTK 的第三方 Widget 能在 Python/JS/Rust 里用，不是因为每个 Widget 都写了多语言 wrapper，而是因为：

```
C ABI + GObject Introspection
        ↓
语言绑定自动生成
```

qlgl 的对应物是：

```
C ABI + manifest
        ↓
官方语言绑定 + 生成器
```

### 9.6 结论

> **Widget 包只对 C ABI 和 manifest 负责；语言封装是绑定的责任。**
>
> 如果每个第三方 Widget 都要自己写 N 种语言 wrapper，统一契约就失败了。
> 正确做法是：第三方提供 C 行为 + manifest，官方绑定暴露通用 `QLWidget`，
> 生成器从 manifest 生成 typed API。

---

## 10. 质量规则

每个 Widget 包必须：

- manifest 完整、可校验；
- 多实例、无全局状态；
- `destroy` 后不再回调；
- 键盘/焦点行为（交互控件）；
- 禁用/错误/选中/打开态；
- 示例 + golden + 边界测试；
- CSS 命名空间：官方 `ql-`，第三方 `qlx-<vendor>-`；
- 不直接摸 core 内部结构，只用公开 API。

### 10.1 版本与兼容

- **包版本**：manifest 的 `version` 用语义化版本；同一 `id` 的破坏性变更必须
  升主版本，并保留旧 manifest 至少一个小版本；
- **契约版本**：manifest 的 `api` 必须是 `qlgl-widget-abi-1`；ABI 变更时改成
  `qlgl-widget-abi-2`，旧包继续按旧字符串注册，不静默混用；
- **typed API**：由 manifest 生成，属于包的公共接口；属性/事件改名等于破坏性
  变更，生成器会在旧名字上留一个 `deprecated` 注释再删除；
- **运行期兼容**：`QLWidgetBehavior` 只在末尾追加可选回调；旧包不认识的字段
  保持 `NULL`，走默认行为；
- **官方 Catalog**：`catalog/widgets.json` 是官方 33 个包的源码索引；
  第三方 Catalog 只收录“仓库 + manifest + 版本 + contract”，不托管二进制。

---

## 11. ViewPager 示例

### 模板

```html
<div class="qlx-viewpager">
  <div class="qlx-viewpager__track" data-slot="pages"></div>
  <div class="qlx-viewpager__dots"></div>
</div>
```

### manifest

```json
{
  "id": "qlx.acme.viewpager",
  "implements": "viewpager",
  "api": "qlgl-widget-abi-1",
  "html": "viewpager.html",
  "css": "viewpager.css",
  "behavior": "qlx_acme_viewpager_behavior",
  "props": [
    { "name": "page", "type": "int" },
    { "name": "count", "type": "int" }
  ],
  "events": ["change"],
  "slots": ["pages"]
}
```

### 应用

```c
QLWidget *vp = ql_widget_bind_capability(ui, "viewpager");
ql_widget_set_int(vp, "page", 2);
ql_widget_on(vp, "change", on_page, user);
```

或生成版：

```c
qlx_viewpager_t *vp = qlx_viewpager_bind(ui, "vp");
qlx_viewpager_set_page(vp, 2);
```

### 官方后来实现

应用改成：

```c
QLWidget *vp = ql_widget_bind(ui, "ql.viewpager");
```

属性/事件仍是 `page` / `change`，业务代码不变。

### 10.1 行为 C 文件参考

> 下面是运行时落地后的参考写法；`QLWidget` / `QLUIEvent` / `ql_widget_*`
> 这些符号属于统一 Widget 运行时，当前仓库还没有实现。
>
> 这份 C 文件是第三方的实现细节，不是应用 API；应用只使用 `QLWidget`。

```c
#include <string.h>
#include <qlgl/qlgl.h>
#include <qlgl/widgets/qlwidget_behavior.h>

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *track;
    int         page;
    int         count;
    int         loop;
    int         dragging;
    ql_coord_t  drag_x0;
    int         drag_page0;
} ViewPager;

static ViewPager *vp_of(QLWidget *w)
{
    return (ViewPager *)ql_widget_private(w);
}

static ql_coord_t page_width(const ViewPager *vp)
{
    const QLRect r = ql_ui_node_rect(vp->track);
    return (r.w > 0) ? r.w : 0;
}

static void goto_page(ViewPager *vp, int page)
{
    if (vp->count <= 0)
        return;
    if (page < 0)
        page = vp->loop ? vp->count - 1 : 0;
    if (page >= vp->count)
        page = vp->loop ? 0 : vp->count - 1;
    if (page == vp->page)
        return;

    vp->page = page;
    const ql_coord_t w = page_width(vp);
    (void)ql_ui_scroll_by(vp->ui, vp->track,
                          (ql_coord_t)(page * w) - vp->track->scroll_x, 0);

    QLValue ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = QL_VALUE_INT;
    ev.i = page;
    (void)ql_widget_emit(vp->w, "change", &ev);
}

static QLErr vp_bind(QLWidget *w, QLUINodeRT *root)
{
    (void)root;
    ViewPager *vp = (ViewPager *)ql_mem_calloc(1, sizeof(*vp));
    if (vp == NULL)
        return QL_ERR_NOMEM;

    vp->w = w;
    vp->ui = ql_widget_ui(w);
    vp->track = ql_widget_find(w, "track");
    if (vp->track == NULL) {
        ql_mem_free(vp);
        return QL_ERR_INVAL;
    }

    int count = 1;
    (void)ql_widget_get_int(w, "count", &count);
    vp->count = (count > 0) ? count : 1;
    vp->loop = ql_widget_get_bool(w, "loop", 0);
    vp->page = ql_widget_get_int(w, "page", 0);
    if (vp->page >= vp->count)
        vp->page = vp->count - 1;

    ql_widget_set_private(w, vp);
    return QL_OK;
}

static void vp_destroy(QLWidget *w)
{
    ViewPager *vp = vp_of(w);
    if (vp != NULL) {
        ql_widget_set_private(w, NULL);
        ql_mem_free(vp);
    }
}

static QLErr vp_set(QLWidget *w, const char *prop, const QLValue *v)
{
    ViewPager *vp = vp_of(w);
    if (vp == NULL || prop == NULL || v == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop, "page") == 0) {
        goto_page(vp, v->i);
        return QL_OK;
    }
    if (strcmp(prop, "count") == 0) {
        vp->count = (v->i > 0) ? v->i : 1;
        if (vp->page >= vp->count)
            goto_page(vp, vp->count - 1);
        return QL_OK;
    }
    if (strcmp(prop, "loop") == 0) {
        vp->loop = v->b ? 1 : 0;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr vp_get(QLWidget *w, const char *prop, QLValue *out)
{
    ViewPager *vp = vp_of(w);
    if (vp == NULL || prop == NULL || out == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop, "page") == 0) {
        out->type = QL_VALUE_INT;
        out->i = vp->page;
        return QL_OK;
    }
    if (strcmp(prop, "count") == 0) {
        out->type = QL_VALUE_INT;
        out->i = vp->count;
        return QL_OK;
    }
    if (strcmp(prop, "loop") == 0) {
        out->type = QL_VALUE_BOOL;
        out->b = vp->loop;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static void vp_event(QLWidget *w, const QLUIEvent *ev)
{
    ViewPager *vp = vp_of(w);
    if (vp == NULL || ev == NULL)
        return;

    if (ev->type == QL_UI_EV_KEY_DOWN) {
        if (ev->key == QL_KEY_LEFT)
            goto_page(vp, vp->page - 1);
        else if (ev->key == QL_KEY_RIGHT)
            goto_page(vp, vp->page + 1);
        return;
    }

    if (ev->type == QL_UI_EV_POINTER_DOWN) {
        vp->dragging = 1;
        vp->drag_x0 = ev->x;
        vp->drag_page0 = vp->page;
        return;
    }

    if (ev->type == QL_UI_EV_POINTER_UP && vp->dragging) {
        vp->dragging = 0;
        const ql_coord_t w = page_width(vp);
        if (w <= 0)
            return;
        const ql_coord_t dx = ev->x - vp->drag_x0;
        int delta = 0;
        if (dx < -w / 4)
            delta = 1;
        else if (dx > w / 4)
            delta = -1;
        goto_page(vp, vp->drag_page0 + delta);
    }
}

const QLWidgetBehavior qlx_acme_viewpager_behavior = {
    .name    = "qlx.acme.viewpager",
    .bind    = vp_bind,
    .destroy = vp_destroy,
    .set     = vp_set,
    .get     = vp_get,
    .event   = vp_event,
};
```

要点：

- `behavior` 只导出**一个符号**，由 manifest 的 `behavior` 指向；
- 状态放在 `ql_widget_private()` 里，一个实例一份；
- 页面切换用 `ql_ui_scroll_by()`，不直接改节点坐标；
- `change` 事件用 `ql_widget_emit()` 发，应用通过 `ql_widget_on()` 接；
- 没有任何 `acme_viewpager_*` 应用 API；
- 当前 `QLWidget` 运行时还没落地，所以这是目标代码，不是现在能编译的代码。

---

## 12. 契约缺失时怎么办：开源 / MIT 治理

qlgl 是 MIT。第三方**可以** fork、可以自己维护分支；但生态上不应该变成
“官方一套 API、第三方一套 API”。缺契约时，推荐顺序是：

### 11.1 先分清缺的是哪一层

| 缺的东西 | 例子 | 处理 |
|---|---|---|
| **core 能力** | 运行期建删、class/state、焦点/IME、滚动、测量 | 提 issue/PR 加到 core |
| **Widget 契约** | `viewpager` 的 props/events/slots 没有定义 | 提契约 PR，或先做本地命名空间契约 |
| **Widget 实现** | 契约有了，但没人写 ViewPager | 第三方直接发 Widget 包 |

core 能力不是 Widget 私有 API。

如果第三方为了写 ViewPager 去摸 `QLUIRoot` 内部字段，说明缺的是 core 能力，
应该补 core，而不是让第三方发明一套 `acme_viewpager_*`。

### 11.2 契约 PR 的最小集

新增一个 Widget 契约，PR 至少要有：

1. **能力名 + 版本**：`viewpager@1`；
2. **props / events / slots**：名字、类型、默认值、语义；
3. **键盘/焦点/无障碍**：Tab、方向键、Esc、选中态；
4. **模板与 CSS**：结构、命名空间、必需子节点；
5. **参考实现或伪代码**：证明契约可实现；
6. **一致性测试**：契约测试，不绑定某个实现；
7. **文档**：示例、边界、失败语义。

### 11.3 第三方可以先自己实现契约

如果 upstream 还没合并，第三方可以：

```json
{
  "id": "qlx.acme.viewpager",
  "implements": "qlx.acme.viewpager@1",
  "api": "qlgl-widget-abi-1",
  "props": ["..."],
  "events": ["..."],
  "slots": ["pages"]
}
```

要求：

- 仍然使用 **`QLWidget` 运行时**；
- 仍然发布 manifest / HTML / CSS / 可选 C 行为；
- 不新增 `acme_viewpager_set_page()` 这种独立 API 家族；
- 用 `qlx.` 命名空间，避免占用官方 `ql.`；
- 契约稳定后，提 PR 把它升级为公共 `viewpager@1`，官方实现和第三方实现
  都按同一契约替换。

### 11.4 官方后来实现了怎么办

- 公共契约：`viewpager@1`；
- 官方实现：`ql.viewpager`；
- 第三方实现：`qlx.acme.viewpager`；
- 应用只换 `id`，或按 capability 自动选；
- 第三方可标 `alias_of` / `compatible_with`；
- 不需要改业务 API，因为底层都是 `QLWidget`。

### 11.5 不应该做的

- 不新增一套 `acme_*` 全局 API 来绕开统一运行时；
- 不直接访问 core 内部结构；
- 不把“MIT 可以 fork”当成“可以分裂生态”的理由；
- 不静默复制一份官方契约再改字段——先提 PR，至少先命名空间化。

一句话：

> **缺 core 能力就补 core；缺 Widget 契约就提契约 PR；实在等不及，可以先做
> 命名空间化的本地契约，但仍然走同一套 `QLWidget` 运行时。**
>
> MIT 允许你 fork，但生态的分裂成本由所有人承担；能 upstream 的尽量 upstream。

---

## 13. 非目标

- 不做运行期插件/`dlopen`；
- 不要求每个 Widget 都有一套手写 API；
- 不要求纯模板实现复杂交互；
- 不做 DOM/JS；
- 不把字符串属性 API 当唯一形式——必须配 manifest 校验和生成器。

---

## 14. 待定问题

1. 官方/第三方 id 命名：`ql.` / `qlx.` 是否足够？
2. 能力名（`viewpager` / `tabs`）由谁维护？是否需要注册表？
3. `QLValue` 支持哪些类型：int/bool/text，还是加 float/尺寸/枚举？
4. 事件 payload 怎么表达：固定参数、结构体，还是 `QLValue`？
5. 生成器放哪：`qltext` 子命令，还是独立 `qlwidgetgen`？
6. 构建期动态包先支持 pkg-config 还是 CMake `find_package`？
7. ABI 冻结后，第三方行为模块的版本检查怎么做？

---

## 15. 结论

> **一个 Widget 运行时，一套 manifest，一套包规范。**
>
> 官方和第三方的区别只在“谁提供实现”，不在“用哪套 API”。
> 官方没做的 ViewPager，第三方按同一契约补；官方以后补上，只换实现 id，
> 业务代码不用换框架。
