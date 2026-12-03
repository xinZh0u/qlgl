# Widget Gallery：一页浏览 25 个控件

<img src="../img/51-gallery-basic.png" alt="Widget Gallery 基础页" width="720">

完整程序：`example/51_widget_gallery`

前面几篇教程按功能分册介绍控件；这一篇把它们放进同一个窗口，用来做两件事：

1. **对照**：同一个 `ql_widget_bind / set / on` 在 25 个控件上长得一样；
2. **验收**：布局、滚动、Tab 切换、弹层、Toast 放在一起时是否还正常。

---

## 1. 运行

```bash
cmake -S . -B build -DQLGL_BUILD_EXAMPLES=ON
cmake --build build -j6
./build/example/example_51_widget_gallery
```

窗口 760×620，顶部四个 Tab：

| Tab | 控件 |
| --- | --- |
| 基础 | Button / IconButton / Badge / Switch / Checkbox / Radio / Accordion / Tooltip / Card / Divider |
| 表单 | Input / FormField / Textarea / Select / Stepper / Slider / Pagination |
| 数据 | Menu / Table / List |
| 反馈 | Progress / Spinner / Dialog / Toast |

Tabs 自己也是这 25 个控件之一，所以“用控件搭控件”这件事是自洽的。

---

## 2. 结构

```
example/51_widget_gallery/
  main.c       绑定、订阅、Toast 计时
  index.html   4 个 .ql-panel + 25 个控件模板
  style.css    卡片、Tab、表单、表格、弹层
```

页面骨架：

```html
<div id="tabs" class="ql-tabs">
  <div class="tabbar">
    <div class="ql-tab">基础</div>
    <div class="ql-tab">表单</div>
    <div class="ql-tab">数据</div>
    <div class="ql-tab">反馈</div>
  </div>

  <div id="panel-basic" class="ql-panel gallery-panel">…</div>
  <div id="panel-form"  class="ql-panel gallery-panel">…</div>
  <div id="panel-data"  class="ql-panel gallery-panel">…</div>
  <div id="panel-feedback" class="ql-panel gallery-panel">…</div>
</div>
```

Tabs 的 behavior 只做两件事：给 `.ql-tab` 打 `checked` 状态，
对 `.ql-panel` 调 `set_hidden()`。面板仍是静态节点，没有运行期建删。

---

## 3. 滚动

窗口高度有限，内容比面板高：

```css
.ql-tabs {
  flex: 1 1 0px;          /* 吃掉 root 的剩余高度 */
  display: flex;
  flex-direction: column;
}

.gallery-panel {
  flex: 1 1 0px;
  overflow: auto;          /* 固定高度 + auto = 可滚动 */
}
```

`flex: 1 1 0px` 的 basis 必须是 0：写成 `flex: 1` 时 basis 是 auto，
内容会先把容器撑高，滚动条就不出现。

<img src="../img/51-gallery-form.png" alt="表单页滚动" width="720">

---

## 4. 绑定

所有控件走同一套 API，绑定失败时一次性报出来：

```c
QLWidget *tabs   = ql_widget_bind(ui, "tabs");
QLWidget *input  = ql_widget_bind(ui, "in-name");
QLWidget *dlg    = ql_widget_bind(ui, "dlg");
QLWidget *toast  = ql_widget_bind(ui, "toast");
/* …25 个 */

if (tabs == NULL || input == NULL || dlg == NULL || toast == NULL /* … */) {
    fprintf(stderr, "Widget 绑定失败（检查模板 class）\n");
    return 1;
}
```

先设初始值、再订阅事件，日志才不会一启动就刷一串：

```c
(void)ql_widget_set_bool(cb, "checked", 1);
(void)ql_widget_set_int(step, "value", 3);
(void)ql_widget_set_int(pg, "value", 30);

(void)ql_widget_on(sw, "change", on_int, (void *)"夜间模式");
(void)ql_widget_on(menu, "select", on_int, (void *)"菜单");
```

事件回调只有三种数据形态：

| 数据 | 事件 |
| --- | --- |
| `int *` | Tabs / Switch / Checkbox / Radio / Accordion / Stepper / Slider / Pagination / Menu / Table / List / Dialog |
| `const char *` | Input / Textarea / Select |
| `void` 忽略 | Button / IconButton 的 `click` |

---

## 5. 弹层与计时

Dialog 是真正的 `<dialog class="ql-dialog">`，`open` 是普通 bool 属性：

```c
ql_widget_set_bool(dlg, "open", 1);          /* Esc / 点遮罩由控件处理 */
ql_widget_on(dlg, "change", on_dialog, NULL);
```

Toast 的 2 秒自动收起由主循环的 frame 回调驱动，不额外开线程：

```c
static int on_frame(QLUIRoot *ui, QLWindow *win, void *user)
{
    if (g_toast_until != 0 && ql_anim_now_ms() >= g_toast_until) {
        g_toast_until = 0;
        ql_widget_set_bool(g_toast, "open", 0);
        return 1;                            /* 这一帧整屏重画 */
    }
    return 0;
}

ql_window_set_frame_cb(win, on_frame, NULL);
```

<img src="../img/51-gallery-dialog.png" alt="Dialog 与 Toast" width="720">

---

## 6. 一处配置

Gallery 里每个控件的行为都会注册节点级点击回调（Tabs 4 个、Pagination 5 个、
Menu 4 个、Table/List 各 3 个，再加按钮与弹层），一页下来超过 32 个：

```c
/* include/qlgl/qlconfig.h */
#define QL_CFG_UI_CLICK_BIND_MAX    64
#define QL_CFG_UI_KEY_BIND_MAX      32
```

两者都是编译期数组上限，不是新的 API。默认值（点击 64 / 按键 32）
对普通页面绰绰有余；一页塞 25 个控件时按键绑定会接近 16，所以这里留了余量。

---

## 7. 边界

- 面板是静态的：切 Tab 只 `set_hidden()`，不建删节点（动态行见教程 33）；
- 滚动只作用于当前面板，Tab 栏和日志固定；
- Menu 的列表没有绝对定位，展开时卡片会变高；要让菜单浮在内容上，
  按教程 29 的做法放在 DOM 末尾并 `position: absolute`；
- Spinner 仍是指标脉冲（`@keyframes` 不支持 `rotate`）；
- Tooltip / Menu 的层级依赖 DOM 顺序，没有跨父节点 stacking context。

---

## 8. 相关

- 25 个控件的逐个说明：[Widget Kit](29_widget_kit.html)
- 第三方包怎么接进来：[第三方 Widget 包](30_third_party_widget.html)
- manifest 与 ABI：[Widget 统一契约](../Widget统一契约.html)
