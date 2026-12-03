# M2 控件：Tree / Date / Popover / VirtualList / ImageViewer / Form

<img src="../img/55-m2-kit.png" alt="M2 控件" width="620">

完整程序：`example/55_m2_kit`

这一篇把 M2 清单里剩下的控件补齐，并顺带展示官方主题：

- Tree
- DatePicker / TimePicker
- Popover / CommandPalette
- VirtualList
- ImageViewer
- Form 校验
- `ql_kit_light.css` / `ql_kit_dark.css` 与图标集
- 官方 `catalog/widgets.json`（33 个包的源码索引）

所有控件仍然是 `ql_widget_bind / set / on`，没有任何特殊入口。

---

## 1. Tree

模板：

```html
<div id="tree" class="ql-tree">
  <div class="ql-tree-node">
    <div class="ql-tree-item">项目</div>
    <div class="ql-tree-children">
      <div class="ql-tree-node"><div class="ql-tree-item">src</div></div>
    </div>
  </div>
</div>
```

```c
QLWidget *tree = ql_widget_bind(ui, "tree");
ql_widget_on(tree, "change", on_tree, NULL);
```

- 点击 item 选中；有子节点时同时展开/收起；
- `↑/↓` 在可见项之间移动，`←/→` 收起/展开，`Home/End` 跳首尾，`Enter` 展开或发 `activate`；
- 展开/收起只对 `.ql-tree-children` 调 `set_hidden()`，不建删节点。

---

## 2. DatePicker / TimePicker

```html
<div id="dp" class="ql-datepicker">
  <div class="ql-datepicker-head">
    <div class="ql-datepicker-prev">‹</div>
    <div class="ql-datepicker-title"></div>
    <div class="ql-datepicker-next">›</div>
  </div>
  <div class="ql-datepicker-grid">…42 个 .ql-datepicker-cell…</div>
</div>
```

```c
ql_widget_set_int(dp, "value", 20261203);   /* YYYYMMDD */
ql_widget_on(dp, "change", on_date, NULL);
```

- `value` 是 `YYYYMMDD` int，`0` 表示未选；
- 点左右箭头换月；点日期发 `change`；
- `←/→` 加减一天，`↑/↓` 加减一周，`PageUp/PageDown` 换月，`Home/End` 月首/月末。

TimePicker 是独立控件，`value` 是 `HHMM`：

```html
<div id="tp" class="ql-timepicker">
  <div class="ql-time-col">
    <div class="ql-time-up">+</div>
    <div class="ql-time-value">12</div>
    <div class="ql-time-down">-</div>
  </div>
  <div class="ql-time-col">…分钟…</div>
</div>
```

`↑/↓` 调分钟，`←/→` 调小时，点 `+/-` 也可。

---

## 3. Popover / CommandPalette

```html
<div id="pop" class="ql-popover">
  <div class="ql-popover-trigger">打开</div>
  <div class="ql-popover-content">内容</div>
</div>
```

```c
ql_widget_set_bool(pop, "open", 1);
ql_widget_on(pop, "change", on_pop, NULL);
```

点 trigger 开合，`Esc` 关闭。层级仍靠 CSS 的 `position: absolute` + z-index，
没有跨父节点的 stacking context；需要盖住后面内容时把 Popover 放在 DOM 末尾。

CommandPalette 是“输入框 + 过滤列表”：

```html
<div id="cmd" class="ql-command-palette">
  <input class="ql-cmd-input" value="">
  <div class="ql-cmd-item">Open File</div>
  <div class="ql-cmd-item">Save</div>
  <div class="ql-cmd-item">Close</div>
</div>
```

输入即过滤（大小写不敏感），`↑/↓` 选，`Enter` 发 `run`（`data` 是 `int*` 下标），
`Esc` 关闭。

---

## 4. VirtualList（窗口池版）

```html
<div id="vl" class="ql-virtual-list">
  <div class="ql-virtual-item"></div> × 6
</div>
```

```c
ql_widget_set_int(vl, "count", 10000);   /* 总条数 */
ql_widget_set_int(vl, "first", 0);       /* 当前窗口第一项 */
ql_widget_set_int(vl, "selected", 0);
```

- 只渲染模板里的 6 行（窗口池），`first` 变就换内容；
- `PageUp/PageDown` 翻一屏，`↑/↓` 选，`Home/End` 跳首尾；
- 文案默认是 `prefix + 序号`，`prefix` 是 text prop。

> 这是**窗口池**版本，不是滚轮驱动的真正虚拟化。真正的虚拟滚动需要 core
> 的 scroll 回调，等下一批再补；当前适合“上万条数据 + 键盘/程序翻页”。

---

## 5. ImageViewer

```html
<div id="iv" class="ql-image-viewer">
  <img class="ql-iv-image" src="a.svg">
  <img class="ql-iv-image" src="b.svg">
  <div class="ql-iv-prev">‹</div>
  <div class="ql-iv-next">›</div>
  <div class="ql-iv-caption"></div>
</div>
```

```c
ql_ui_register_image_file(ui, "a.svg", "assets/a.svg");
ql_ui_register_image_file(ui, "b.svg", "assets/b.svg");
ql_widget_set_int(iv, "index", 1);
```

多张图都放在模板里，切换只 `set_hidden()`；`←/→`/按钮循环，
caption 自动显示 `当前 / 总数`。

---

## 6. Form 校验

FormView 只是事件容器：

```html
<div id="form" class="ql-form">
  <div id="f-name" class="ql-form-field">
    <div class="ql-form-label">昵称</div>
    <div id="in-name" class="ql-input"><input class="ql-input-control"></div>
    <div class="ql-form-error"></div>
  </div>
</div>
```

```c
static const QLKitRule rules[] = {
    { "in-name", "f-name", QL_KIT_RULE_REQUIRED, 0, NULL, "昵称不能为空" },
    { "in-name", "f-name", QL_KIT_RULE_MIN_LEN, 2, NULL, "至少 2 个字符" },
};

int bad = -1;
if (ql_kit_form_validate(form, rules, 2, &bad) == QL_OK) {
    /* 全部通过；submit 已经发出 */
} else {
    /* 第 bad 条失败；对应 FormField 的 error 已写入 */
}
```

支持的规则：

| 规则 | 含义 |
|---|---|
| `QL_KIT_RULE_REQUIRED` | 不能为空 |
| `QL_KIT_RULE_MIN_LEN` | 最短长度 `arg` |
| `QL_KIT_RULE_MAX_LEN` | 最长长度 `arg` |
| `QL_KIT_RULE_EQUALS` | 等于 `equals` |

校验通过发 `submit`，失败发 `invalid`（`data` 是 `int*` 规则下标）。

---

## 7. 主题与图标

安装后：

```
<prefix>/share/qlgl/theme/ql_kit_light.css
<prefix>/share/qlgl/theme/ql_kit_dark.css
<prefix>/share/qlgl/theme/ql_kit_high_contrast.css
<prefix>/share/qlgl/icons/*.svg
```

主题只定义 `.ql-*`，不加全局 reset；应用把自己的布局 CSS 拼在后面即可。
`example/55_m2_kit` 就是运行时把主题和 `style.css` 拼起来再编译：

```c
char *css = malloc(strlen(theme) + strlen(app) + 2);
strcpy(css, theme);
strcat(css, "\n");
strcat(css, app);
QLUIDoc *doc = ql_ui_load_html(html, css);
```

图标是单色 SVG，用 `mask-image` 跟随主题色：

```css
.icon-check {
  width: 16px;
  height: 16px;
  background-color: #0969DA;
  mask-image: url(check.svg);
}
```

---

## 8. 边界

- Popover / CommandPalette / Tooltip / Menu 都没有跨父节点 stacking context，
  要盖住后面的内容就放在 DOM 末尾；
- VirtualList 是窗口池，不是滚轮虚拟滚动；
- DatePicker 没有“日期 + 时间”合一的弹层，时间用独立 TimePicker；
- Tree 最多收集 32 个 item；更大的树需要虚拟化；
- Form 校验是规则数组，不是完整 model/binding 框架；
- ImageViewer 只切换模板里已经存在的图，不支持运行期换 `src`。

---

## 9. 相关

- 25 个 M1 控件：[Widget Kit](29_widget_kit.html)
- 运行期建删：[动态列表](33_dynamic_list.html)
- 安装与 typed API：[安装后的 Widget Kit](32_installed_kit.html)
- 契约与 manifest：[Widget 统一契约](../Widget统一契约.html)
