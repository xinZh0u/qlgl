# Widget Kit：25 个官方控件

<img src="../img/47-widget-kit.png" alt="Widget Kit 浅色" width="420">
<img src="../img/47-widget-kit-dark.png" alt="Widget Kit 深色" width="420">

完整程序：`example/47_widget_kit/`  
运行时：`include/qlgl/qlwidget.h`、`src/widget/qlwidget.c`  
官方包：`widgets/ql_kit.h`、`widgets/ql_kit.c`

这篇只讲一件事：

> **官方控件和第三方控件走同一套 `QLWidget`，没有 `ql_kit_button_set_label()`
> 这种专用 API。**

---

## 1. 三步用起来

```c
qlgl_init();
ql_kit_register_all();                 /* ① 注册包（官方只是第一方包） */

QLUIRoot *ui = ql_ui_load_html_file("index.html", "style.css");

QLWidget *save = ql_widget_bind(ui, "btn-save");      /* ② 按节点 id 绑定 */
ql_widget_on(save, "click", on_save, NULL);           /* ③ 订阅事件 */
ql_widget_set_text(save, "label", "保存设置");
```

`ql_widget_bind()` 靠**模板根节点的 class** 识别类型：

| 包 | 根节点 class | props | events |
|---|---|---|---|
| `ql.button` | `ql-button` | `label`、`disabled` | `click` |
| `ql.switch` | `ql-switch` | `checked`、`disabled` | `change` |
| `ql.tabs` | `ql-tabs` | `selected` | `change` |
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

拼错属性名、类型不对、事件没声明，运行时直接返回 `QL_ERR_INVAL`，
不用等到界面上"看起来没反应"才发现。

---

## 2. 模板怎么写

```html
<div id="tabs" class="ql-tabs">
  <div class="tabbar">
    <div class="ql-tab">通用</div>
    <div class="ql-tab">外观</div>
  </div>

  <div class="ql-panel">…第一页…</div>
  <div class="ql-panel">…第二页…</div>
</div>

<div id="sw" class="ql-switch">
  <div class="ql-switch-knob"></div>
</div>

<div id="btn" class="ql-button">保存</div>

<div id="ff-name" class="ql-form-field">
  <div class="ql-form-label">昵称</div>
  <div id="in-name" class="ql-input">
    <input class="ql-input-control" type="text" value="gzx">
  </div>
  <div class="ql-form-help">2–20 个字符</div>
  <div class="ql-form-error"></div>
</div>

<div id="ff-theme" class="ql-form-field">
  <div class="ql-form-label">主题色</div>
  <div id="sel-theme" class="ql-select">
    <select class="ql-select-control">
      <option>蓝色</option><option>绿色</option><option>紫色</option>
    </select>
  </div>
</div>

<dialog id="dlg" class="ql-dialog">
  <div class="ql-dialog-title">确认操作</div>
  <div class="ql-dialog-body">Esc 和点遮罩都会关闭。</div>
</dialog>

<div id="toast" class="ql-toast">
  <div class="ql-toast-text">已保存</div>
</div>
```

```css
.ql-tab { width: 96px; height: 34px; line-height: 34px; text-align: center;
          color: #57606A; border-bottom: 2px solid #F6F8FA; }
.ql-tab:checked { color: #0969DA; border-bottom-color: #0969DA; }

.ql-switch { width: 44px; height: 24px; border-radius: 12px;
             background-color: #D0D7DE; position: relative; }
.ql-switch:checked { background-color: #0969DA; }
.ql-switch-knob { position: absolute; left: 3px; top: 3px; width: 18px; height: 18px;
                  border-radius: 9px; background-color: #FFFFFF;
                  transition: transform 120ms; transform: translateX(0px); }
.ql-switch-knob:checked { transform: translateX(20px); }
```

要点：

- **选中 / 勾选 / 禁用**全部是构建期变体（`:checked` / `:disabled`），
  运行期只改状态位，不做 CSS 选择器匹配；
- 开关的位移用 `transform`（绘制期生效），不要用 `left` / `margin`
  （布局期不读状态变体）；
- Tabs 面板的显隐由 Widget 调 `ql_ui_node_set_hidden()`，不建删节点。

---

## 3. 交互是谁做的

| 控件 | 行为 |
|---|---|
| Button | 点击 / 回车 / 空格 → `click`；`disabled` 时不发 |
| Switch | 点击 / 回车 / 空格 → 翻转 → `change`（`data` 是 `int*`） |
| Tabs | 点击 tab、`←/→/Home/End` → 切页 → `change`（`data` 是 `int*`） |
| Input | 输入/粘贴/回车 → `change`（`data` 是 `const char*`）；`disabled` 时不接编辑 |
| Select | 选择或程序改 `selected` → `change`（`data` 是选中项文字） |
| FormField | 只负责 `label/help/error` 三行文字的显隐；错误为空时自动收起 |
| Dialog | `open` 打开/关闭；Esc、点遮罩也会发 `change` |
| Toast | `open` 控制显隐；点击发 `dismiss`；显示时长由应用决定 |
| Accordion | 点标题切换；互斥展开；`↑↓←→ / Home / End` 也能切 |
| Stepper | 点 ± 或方向键改值，自动夹在 `min..max` |
| Pagination | 点页码 / prev / next；`←→ / Home / End` 也能翻页 |
| Table | 点行 / `↑↓ Home End` 选中；`Enter` 发 `activate` |
| Menu | 点按钮开合；点条目或 `↑↓ + Enter` 选择；`Esc` 关闭 |
| Slider | 点击/拖动/方向键/Home/End 改值；用 `<progress>` 画填充 |
| Checkbox | 点击切换；`label` 可直接改文案；禁用时不响应 |
| Radio | 点击选中；同一 `.ql-radio-group` 内互斥 |
| Textarea | 与 Input 同一套行为（value / disabled / change） |
| IconButton | 与 Button 同一套行为，class 不同、适合图标按钮 |
| List | 静态行（`.ql-list-item`）；点行 / 方向键选中，Enter 发 activate |
| Progress | `value` / `max` 驱动 `<progress>` 的完成度 |
| Tooltip | hover 进入/离开自动显隐；也可用 `open` 强制 |
| Card / Badge / Divider / Spinner | 纯模板包（Spinner 用 scale 脉冲动画） |

事件回调签名统一：

```c
static void on_change(QLWidget *w, const char *event, void *data, void *user)
{
    int value = *(const int *)data;     /* 只在回调期间有效 */
}
```

---

## 4. “夜间模式”是真的换主题

示例里的开关不是改一个 `background-color`，而是**重新载入另一份 CSS**：

```c
/* 事件回调里只记下意图，不立刻换 */
static void on_night(...)
{
    g_pending_dark = *(const int *)data;
}

/* 下一帧再换：不能在一键派发过程中销毁 Widget */
static int on_frame(QLUIRoot *ui, QLWindow *win, void *user)
{
    if (g_pending_dark >= 0) {
        apply_theme(win, g_pending_dark);
        g_pending_dark = -1;
        return 1;                     /* 整帧重绘 */
    }
    return 0;
}
```

`apply_theme()` 的顺序（也就是“换主题不重启”的真实边界）：

```c
int tab, night, wrap;
ql_widget_get_int(g_w.tabs, "selected", &tab);      /* 1. 存状态 */
ql_widget_get_bool(g_w.night, "checked", &night);

QLUIRoot *next = ql_ui_load_html_file("index.html", dark ? "dark.css"
                                                                : "light.css");
ql_widget_destroy(...);              /* 2. 先销毁 Widget（摘掉输入绑定） */
ql_window_set_ui(win, next);         /* 3. 窗口换 root */
ql_ui_free(old);                     /* 4. 释放旧 root */

ql_ui_set_transitions_enabled(next, 0);             /* 5. 迁移期间关过渡 */
bind_widgets();                      /* 6. 重新绑定 */
ql_widget_set_int(g_w.tabs, "selected", tab);       /* 7. 迁移状态 */
ql_widget_set_bool(g_w.night, "checked", night);
ql_ui_set_transitions_enabled(next, 1);             /* 8. 恢复过渡 */
```

第 5 步很关键：新树的开关默认是「关」，迁移时再设成「开」——如果过渡开着，
**每个被迁移的控件都会把默认值到目标值再滑一遍**。关掉过渡后状态直接落位，
只有用户真正操作时才播动画。

要点：

- 换主题 = **重新解析 HTML/CSS + 建新树**，不是 CSSOM 原地换表；
- 输入框内容、滚动位置、焦点默认会丢，应用按 id 自己迁移；
- 必须先销毁 Widget 再释放旧 root，否则回调里留着悬垂节点；
- 不能在点击回调里直接换：`ql_window_set_frame_cb()` 延后一帧最省事。

---

## 5. 浮层：Dialog / Toast

Dialog 直接用 core 的 `<dialog>`（遮罩、居中、Esc 都由 core 处理）：

```c
QLWidget *dlg = ql_widget_bind(ui, "dlg");
ql_widget_on(dlg, "change", on_dialog, NULL);   /* Esc / 点遮罩也会发 */
ql_widget_set_bool(dlg, "open", 1);
```

Toast 是普通节点 + `set_hidden()`：

```c
ql_widget_set_text(toast, "text", "已保存");
ql_widget_set_bool(toast, "open", 1);
/* 2 秒后在 frame_cb 里 set open 0；点一下会发 dismiss */
```

Widget **不内置计时器**：显示多久由应用控制。示例在
`ql_window_set_frame_cb()` 里做 2 秒超时，并在换主题时把 Toast 收起。

<img src="../img/47-widget-kit-dialog.png" alt="Dialog" width="420">

---

## 6. Accordion / Stepper / Pagination

- Accordion 用 `set_hidden()` 切面板，互斥展开；`open` 是展开项下标，`-1` = 全收起；
- Stepper 点击 / 方向键 / Home / End 改值，自动夹在 `min..max`；
- Pagination 的页面按钮在模板里预先写好（最多 12 个），Widget 负责页码文本与选中态。

```html
<div id="acc" class="ql-accordion">
  <div class="ql-accordion-head">账号与同步</div>
  <div class="ql-accordion-body">…</div>
  <div class="ql-accordion-head">通知</div>
  <div class="ql-accordion-body">…</div>
</div>

<div id="step" class="ql-stepper">
  <div class="ql-stepper-dec">−</div>
  <div class="ql-stepper-value">3</div>
  <div class="ql-stepper-inc">+</div>
</div>
```

<img src="../img/47-widget-kit-more.png" alt="Accordion / Stepper / Pagination" width="420">

---

## 7. 数据控件：Table / Menu / Slider

```html
<table id="tbl" class="ql-table">
  <thead><tr><th>名称</th><th>大小</th></tr></thead>
  <tbody>
    <tr class="ql-row"><td>a.c</td><td>48 KB</td></tr>
    <tr class="ql-row"><td>b.c</td><td>12 KB</td></tr>
  </tbody>
</table>

<div id="menu" class="ql-menu">
  <div class="ql-menu-button">文件</div>
  <div class="ql-menu-list">
    <div class="ql-menu-item">打开</div>
    <div class="ql-menu-item">保存</div>
  </div>
</div>

<div id="vol" class="ql-slider">
  <progress class="ql-slider-fill" max="100" value="40"></progress>
</div>
```

- Table 只做静态行（模板里写死），Widget 负责选中态与键盘；动态行要等运行期建树；
- Menu 的面板用 `set_hidden()`；弹出层要盖住后面的内容，就把菜单放到 DOM 末尾
  并绝对定位（本库没有跨父节点的 stacking context）；
- Slider 用 `<progress>` 画填充，拖动区域就是整条 track，没有独立 thumb；
- Slider 的拖动依赖 core 的 `ql_ui_set_node_pointer_cb()`（按下后捕获 MOVE/UP）。

完整示例：`example/48_widget_data`。

<img src="../img/48-widget-data.png" alt="Table / Menu / Slider" width="460">

---

## 8. M1 补全控件

`example/49_m1_kit` 把 M1 剩下的控件放在一页：

- Checkbox / Radio（含 `ql-radio-group` 互斥）；
- Textarea / IconButton；
- 静态 List（动态行等 P2 运行期建删）；
- Progress / Spinner / Badge / Divider / Card；
- Tooltip（hover 显示；由 core 的 `ql_ui_set_node_hover_cb()` 驱动）。

<img src="../img/49-m1-kit.png" alt="M1 Kit" width="460">

已知边界：

- List 是静态行；动态增删要等运行期建树；
- Spinner 的关键帧只能用 `translate/scale`（本库不支持 `@keyframes` 里的 `rotate`），
  所以是脉冲而不是转圈；
- Tooltip 用绝对定位，覆盖后面的内容时同样需要放在 DOM 末尾。

---

## 9. 和第三方包的关系

第三方包不需要新的 API：

```c
QLWidget *vp = ql_widget_bind_capability(ui, "viewpager");
ql_widget_set_int(vp, "page", 2);
ql_widget_on(vp, "change", on_page, NULL);
```

官方 Kit 的 manifest 也不是手写的：`widgets/{button,switch,tabs}.json`
由 `tools/qlwidget/qlwidget.py` 在构建期生成 C 表。第三方包同样：

```bash
python3 tools/qlwidget/qlwidget.py check    viewpager/manifest.json
python3 tools/qlwidget/qlwidget.py manifest viewpager/manifest.json --out build/
```

```cmake
ql_widget_package(qlx_viewpager
    MANIFESTS viewpager/manifest.json
    SOURCES   viewpager/viewpager.c)
```

字段、生成物和“明确失败”清单见 `doc/Widget统一契约.md` §3。

---

## 10. 当前边界

- 运行期建删只到 core 层（`ql_ui_node_create/destroy/move`）；List/Table 仍是静态行，
  Tabs 仍用 `set_hidden` 切面板；
- Tabs 最多 8 页（`QL_KIT_TABS_MAX`），节点级点击绑定默认上限 64
  （`QL_CFG_UI_CLICK_BIND_MAX`，Gallery 那种一页放很多控件的页面会用到）；
- `ql_widget_destroy()` 必须在 `ql_ui_free()` 之前；
- 一个节点同时只会有一个 Widget 实例。

25 个控件放在同一页的完整验收见教程 31：`example/51_widget_gallery`。
