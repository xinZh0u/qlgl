# 第三方 Widget 包：Rating

<img src="../img/50-third-party-widget.png" alt="第三方 Rating" width="440">

完整程序：`example/50_third_party_widget`

这个控件**不在 core，也不在官方 Kit**。它只做三件事：

1. 写一份 `manifest.json`；
2. 写一个 `QLWidgetBehavior`（C 行为）；
3. 在 CMake 里 `ql_widget_package()`。

应用侧仍然只写 `ql_widget_bind / set / on`，和官方控件完全一样。

---

## 1. 包目录

```
example/50_third_party_widget/
  packages/rating/
    manifest.json
    rating.c
  main.c
  index.html
  style.css
```

第三方包不需要为 Python/Rust/C# 写 wrapper；它们通过官方语言绑定
使用同一个 `QLWidget` 运行时（见 [Widget 统一契约](../Widget统一契约.html) §9）。

---

## 2. manifest.json

```json
{
  "id": "qlx.demo.rating",
  "name": "Rating",
  "version": "1.0.0",
  "api": "qlgl-widget-abi-1",
  "implements": "rating",
  "host_class": "qlx-rating",
  "behavior": "qlx_demo_rating_behavior",
  "c_name": "qlx_demo_rating",
  "props": [
    { "name": "value", "type": "int" },
    { "name": "max", "type": "int" }
  ],
  "events": ["change"]
}
```

- `host_class`：模板根节点的 class，`ql_widget_bind()` 靠它识别类型；
- `behavior`：C 行为的导出符号；
- `c_name`：生成的 C 符号前缀（`qlx_demo_rating_register()` 等）。

---

## 3. 行为模块

```c
#include <qlgl/qlgl.h>
#include "rating_manifest.h"      /* 构建期生成 */

const QLWidgetBehavior qlx_demo_rating_behavior = {
    .abi = QL_WIDGET_ABI,
    .manifest = &qlx_demo_rating_manifest,
    .create = rating_create,
    .destroy = rating_destroy,
    .set_prop = rating_set,
    .get_prop = rating_get,
};
```

实现只使用公开 API：

```c
ql_ui_find_by_class / ql_ui_node_first_child / ql_ui_node_next_sibling
ql_ui_set_node_click_cb / ql_ui_set_node_key_cb
ql_ui_node_set_state
ql_widget_emit
```

不需要碰 `QLUIRoot` / `QLUINodeRT` 的内部字段。

---

## 4. CMake

```cmake
ql_widget_package(qlx_demo_rating
    MANIFESTS
        ${CMAKE_CURRENT_SOURCE_DIR}/50_third_party_widget/packages/rating/manifest.json
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/50_third_party_widget/packages/rating/rating.c)

target_link_libraries(example_50_third_party_widget PRIVATE qlx_demo_rating)
```

生成物：

```
<build>/example/rating_manifest.h
<build>/example/rating_manifest.c
```

> 文件名约定：`manifest.json` 默认用**所在目录名**（`rating`）作为前缀；
> 其它文件名（如 `button.json`）用文件名。也可以用 `--name` 显式覆盖。

---

## 5. 应用

```c
qlgl_init();
qlx_demo_rating_register();          /* 只注册这个包 */

QLUIRoot *ui = ql_ui_load_html_file("index.html", "style.css");
QLWidget *rating = ql_widget_bind(ui, "rating");

ql_widget_set_int(rating, "value", 3);
ql_widget_on(rating, "change", on_rating, NULL);
```

模板：

```html
<div id="rating" class="qlx-rating">
  <div class="qlx-rating-star">★</div>
  <div class="qlx-rating-star">★</div>
  <div class="qlx-rating-star">★</div>
  <div class="qlx-rating-star">★</div>
  <div class="qlx-rating-star">★</div>
</div>
```

交互：点星星、`←/→/Home/End` 改值，`change` 的 `data` 是 `int*`。

---

## 6. 边界

- 仍然是**构建期链接**：不做运行期插件/`dlopen`；
- 包需要自己提供模板 HTML/CSS（示例里就是应用的 `index.html`）；
- 动态创建/删除节点还不支持（静态模板）；
- 官方 Catalog 只索引源码仓库，不托管二进制（见 [Widget 生态规划](../Widget生态规划.html) §11）。
