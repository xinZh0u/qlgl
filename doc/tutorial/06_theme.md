# 换皮肤

<img src="../img/06-theme-dark.png" alt="深色" width="260">
<img src="../img/06-theme-light.png" alt="浅色" width="260">
<img src="../img/06-theme-warm.png" alt="暖色" width="260">

完整程序：`example/06_theme/main.c`

三张图是**同一份 HTML**，只有 CSS 不同。例程目录里就是三份 CSS：

```
example/06_theme/
  index.html      结构（三套皮肤共用）
  dark.css
  light.css
  warm.css
```

```html
<!-- example/06_theme/index.html -->
<div id="root">
  <div class="title">换皮肤</div>
  <div class="row">
    <div class="chip on">选中</div>
    <div class="chip">普通</div>
  </div>
  <div class="body">同一份 HTML，三份 CSS。</div>
</div>
```

```c
/* 结构只写一次：换皮肤就是换这一个 CSS 文件 */
QLUIRoot *ui = ql_ui_load_html_file(QL_EX_DIR "/index.html",
                                   QL_EX_DIR "/dark.css");
```

## 为什么这很便宜

编译一次是毫秒级的，而且**产物就是静态表** —— 换完皮肤之后，运行期的性能与
"构建期编译出来的"完全一样：没有解析、没有匹配、没有额外的间接层。

所以"换皮肤"的成本 = 一次编译。可以直接这么写：

```c
void apply_theme(QLWindow *win, const char *css_path)
{
    /* 结构每次都一样，只是 CSS 换了 */
    QLUIRoot *ui = ql_ui_load_html_file(QL_EX_DIR "/index.html", css_path);
    if (ui == NULL) {
        fprintf(stderr, "皮肤编译失败，保留旧皮肤：%s\n",
                ql_ui_text_last_error());
        return;                        /* ← 失败就不换，别半个正确 */
    }
    ql_window_set_ui(win, ui);         /* 摘旧 root 的输入汇 */
    /* 旧 root 仍归你：ql_ui_free(旧 ui) */
}
```

失败时保留旧皮肤是这个例程刻意示范的：**明确失败优于半个正确**。

## 三套主题的差别只有变量

看三份 CSS，它们的**结构完全一样**，只有颜色和圆角不同：

| | 深色 | 浅色 | 暖色 |
|---|---|---|---|
| 背景 | `#0E1116` | `#FAFAFA` | `#241A12` |
| 标题 | `#E6EDF3` | `#1F2328` | `#FFE0B2` |
| 选中态 | `#2E6BE6` | `#0969DA` | `#E8743B` |

真做产品时，用 **CSS 变量** + 一次替换最省事：

```css
:root { --accent: #2E6BE6; --bg: #0E1116; }
.btn { background-color: var(--accent); }
.page { background-color: var(--bg); }
```

`var()` 在**构建期**就被替换成具体值（可以带 fallback：`var(--x, 3px)`），
运行期一个变量都不留 —— 所以它和"编译期定死"的设计并不冲突。

换主题的两种做法：

1. **每个主题一份 `.css`**，构建时选一份（体积最省）；
2. 保持同一份 CSS，只在 `:root` 里改值（维护最省），重新跑一次 `qltext`。

> **没有“原地换样式表”的 API**：`QLUIDoc.styles` 是 `const QLUIStyle *`，
> 样式表是只读的静态数据 —— 这正是"编译期定死"的前提。
>
> 但**运行期换主题是支持的**，方式是重新加载一份文档：
>
> ```c
> QLUIRoot *next = ql_ui_load_html_file("index.html", "user.css");
> if (next != NULL) {
>     ql_window_set_ui(win, next);   /* 摘旧 root 的输入汇 */
>     ql_ui_free(old_ui);            /* 旧 root 归你释放 */
> }
> ```
>
> 这不是重启进程，而是重新解析 HTML/CSS、建一棵新树。
> 代价是：输入框内容、滚动位置、焦点、动画状态**默认会丢**；
> 需要保留时，应用自己按 id 迁移。
>
> 想"运行期只改几个颜色"且不重建树，最省事的是给那几处单独建节点，
> 改它自己的 `background-color` —— 但那也不是改样式表，是把颜色写进绘制调用。

## 用外部 CSS 文件

例程支持直接吃一份 CSS：

```bash
./build/example/example_06_theme my.css
```

试着自己改一份 `my.css`（把 `example/06_theme/dark.css` 抄一份改颜色），
跑一下 —— 三分钟内你就能体会到"改界面不用重编译"。

## 运行期 CSS / 换主题：能做什么、不能做什么

| 需求 | 当前支持 | 说明 |
|---|---|---|
| 启动时选主题 | ✅ | `ql_ui_load_html_file(html, theme.css)` |
| 运行期换主题 | ✅ | 重新 load + `ql_window_set_ui()`，不重启进程 |
| 换主题时保留滚动/焦点/输入值 | ⚠️ | 默认丢失，需应用按 id 迁移 |
| 只换 CSS、不重建节点树 | ❌ | 没有原地样式表切换 API |
| 用户自己写 CSS 文件 | ✅ | 需要 `QLGL_BUILD_TEXT_PARSER=ON`（桌面默认） |
| MCU / 关掉运行期解析 | ❌ | 只能加载构建期 `.qlui` / C 表 |
| 任意网页 CSS 原样加载 | ❌ | 只支持 qlgl 的 CSS 子集，不支持的项构建期报错 |
| 每帧改样式 | ❌ | 不是 CSSOM，不要按浏览器方式用 |

这里的“运行期解析”指的是：

```c
QLUIRoot *ui = ql_ui_load_html_file(html_path, css_path);
```

它会真正解析 HTML + CSS，产出一棵新的 `QLUIRoot`。
它**不是** CSSOM：

- 没有 `element.style`；
- 没有 `getComputedStyle`；
- 没有“改一个 class 立即重算所有匹配节点”；
- 换主题 = 重新编译一份文档。

如果你的主题只是“内置 light/dark”，更推荐：

1. 构建期准备多份 CSS / `.qlui`；
2. 运行时选一份加载；
3. 需要保留状态时，按 id 迁移；
4. 以后如果要做“原地换主题”，再引入预编译的 theme table / token 表，
   而不是运行期 CSSOM。

## 存成 `.qlui` 缓存

编译结果可以再序列化成二进制，下次直接加载，连解析都省了：

```c
ql_ui_doc_save(doc, "theme-dark.qlui");   /* 一次 */

/* 之后每次启动 */
QLUIDoc *doc = ql_ui_load_file("theme-dark.qlui");
```

`.qlui` 里就是那份静态数据 + 头部校验（magic / 版本 / 结构体大小 / FNV-1a 校验和）。
损坏的文件会被明确拒绝（7 类损坏输入都有测试），不会画出一半。

> 注意：`.qlui` **不是跨架构可移植的** —— 结构体布局随 ABI 变化。它是"同机缓存"，
> 不是"发布格式"。发布还是走构建期编译。

## 皮肤与"构建期编译"怎么配合

推荐的做法是**两者都用**：

| 用途 | 路径 |
|---|---|
| 界面结构（HTML） | 构建期编译进二进制（零成本） |
| 可选皮肤（CSS） | 运行期编译 + `.qlui` 缓存 |
| 开发调试 | 运行期编译，改完重启就看 |

因为 `ql_ui_load_text` 与构建期 `qltext` 走的是**同一段代码**，两条路径产出的数据**逐字节相同**，可以随便混。

---

上一章：[动画](05_animation.html) ｜ 下一章：[进阶](07_advanced.html)
