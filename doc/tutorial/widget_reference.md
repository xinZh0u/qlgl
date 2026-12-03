# Widget 参考（33 个官方包）

> 由 `widgets/*.json` 生成；改 manifest 后重新生成本页。
> 用法、键盘和边界见教程 29–34。

| 控件 | id | host class | props | events |
|---|---|---|---|---|
| Accordion | `ql.accordion` | `ql-accordion` | open:int | change |
| Badge | `ql.badge` | `ql-badge` | — | — |
| Button | `ql.button` | `ql-button` | label:text, disabled:bool | click |
| Card | `ql.card` | `ql-card` | — | — |
| Checkbox | `ql.checkbox` | `ql-checkbox` | checked:bool, disabled:bool, label:text | change |
| CommandPalette | `ql.commandpalette` | `ql-command-palette` | selected:int, open:bool | run, change |
| DatePicker | `ql.datepicker` | `ql-datepicker` | value:int | change |
| Dialog | `ql.dialog` | `ql-dialog` | open:bool, title:text | change |
| Divider | `ql.divider` | `ql-divider` | — | — |
| FormField | `ql.formfield` | `ql-form-field` | label:text, help:text, error:text | — |
| Form | `ql.formview` | `ql-form` | — | submit, invalid |
| IconButton | `ql.iconbutton` | `ql-icon-button` | label:text, disabled:bool | click |
| ImageViewer | `ql.imageviewer` | `ql-image-viewer` | index:int | change |
| Input | `ql.input` | `ql-input` | value:text, disabled:bool | change |
| List | `ql.list` | `ql-list` | selected:int | change, activate |
| Menu | `ql.menu` | `ql-menu` | open:bool, selected:int | select, change |
| Pagination | `ql.pagination` | `ql-pagination` | page:int | change |
| Popover | `ql.popover` | `ql-popover` | open:bool | change |
| Progress | `ql.progress` | `ql-progress` | value:int, max:int | — |
| Radio | `ql.radio` | `ql-radio` | checked:bool, disabled:bool | change |
| Select | `ql.select` | `ql-select` | selected:int, disabled:bool | change |
| Slider | `ql.slider` | `ql-slider` | value:int, min:int, max:int | change |
| Spinner | `ql.spinner` | `ql-spinner` | — | — |
| Stepper | `ql.stepper` | `ql-stepper` | value:int, min:int, max:int | change |
| Switch | `ql.switch` | `ql-switch` | checked:bool, disabled:bool | change |
| Table | `ql.table` | `ql-table` | selected:int | change, activate |
| Tabs | `ql.tabs` | `ql-tabs` | selected:int | change |
| Textarea | `ql.textarea` | `ql-textarea` | value:text, disabled:bool | change |
| TimePicker | `ql.timepicker` | `ql-timepicker` | value:int | change |
| Toast | `ql.toast` | `ql-toast` | text:text, open:bool | dismiss |
| Tooltip | `ql.tooltip` | `ql-tooltip` | text:text, open:bool | — |
| Tree | `ql.tree` | `ql-tree` | selected:int | change, activate |
| VirtualList | `ql.vlist` | `ql-virtual-list` | count:int, first:int, selected:int, prefix:text | change, activate |

---

## 公共约定

- 绑定：`ql_widget_bind(ui, id)`，id 是模板节点的 `id`；
- 属性：`ql_widget_set_int/bool/text`、`ql_widget_get_*`；
- typed API：`#include <qlgl/widgets/<stem>_api.h>`（安装后）；
- 事件 `data`：`int*` / `const char*` / `NULL`，见各教程；
- 生命周期：`ql_widget_destroy()` 在 `ql_ui_free()` 之前；
- 运行期建删后，List/Table 调 `ql_kit_list_refresh()` / `ql_kit_table_refresh()`。

## 生成物

每个包由 `ql_widget_package()` 生成：

```
<stem>_manifest.h / .c   manifest 表 + register()
<stem>_api.h             typed bind/set/get/on_*
```

## 主题 / 图标 / Catalog

```
<prefix>/share/qlgl/theme/ql_kit_light.css
<prefix>/share/qlgl/theme/ql_kit_dark.css
<prefix>/share/qlgl/icons/*.svg
<prefix>/share/qlgl/catalog.json
```
