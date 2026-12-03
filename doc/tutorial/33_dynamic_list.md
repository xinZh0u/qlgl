# 运行期建删：动态列表

<img src="../img/53-dynamic-list.png" alt="运行期建删动态列表" width="520">

完整程序：`example/53_dynamic_list`

前面所有页面的节点都是构建期定死的，列表长度改不了。这一章补上 P2 的第一层：
**运行期 create / destroy / move**，并且保证已有节点地址不变。

---

## 1. 为什么不用 `ql_ui_repeat()`

`ql_ui_repeat()` 也能复制列表，但它会重新分配整个节点数组，调用之后**所有
`QLUINodeRT*` 都失效**：

```c
ql_ui_repeat(ui, tpl, n);
/* 之前保存的 tpl / 其他行 / 焦点节点都成了野指针 */
```

动态列表需要“添加一行，其他行和模板指针别动”。所以新增的 API 用**预留槽位**：

- `ql_ui_build()` 时按 `QL_CFG_UI_DYNAMIC_NODE_MAX` 多分配一段 `QLUINodeRT`；
- create 从空闲链取一个槽，destroy 把子树标成 `DEAD` 并还回空闲链；
- 数组不 realloc，已有节点地址稳定。

代价是每棵界面预留 `槽位数 × sizeof(QLUINodeRT)`。桌面 CMake 默认 128 个槽；
MCU 裸机构建不开这个 feature，头文件默认 0，零额外内存。

---

## 2. 三个 API

```c
QLUINodeRT *row = ql_ui_node_create(ui, tpl, list, NULL);  /* 克隆模板，追加 */
ql_ui_set_text_copy(ui, row, "第 4 项");

ql_ui_node_move(ui, row, list, tpl);        /* 挪到模板前面，不搬数组 */

ql_ui_node_destroy(ui, row);                /* 删整棵子树，槽位可复用 */
```

语义：

| 调用 | 行为 |
|---|---|
| `create(ui, tpl, parent, before)` | 复制 `tpl` 整棵子树；`before == NULL` 追加 |
| `destroy(ui, node)` | 摘链、标记 DEAD、清理该子树的节点级回调/焦点/过渡 |
| `move(ui, node, parent, before)` | 只改树链与 `depth`，节点地址不变 |
| `ql_ui_node_alive(node)` | 槽位是否还活着 |
| `ql_ui_node_capacity(ui)` / `active_count(ui)` | 槽位诊断 |

根节点不能当模板、不能删、不能移；也不能把节点挪进自己的子树。

---

## 3. 结构变了要重排

create / destroy / move 只改树，不会自动重跑布局：

```c
ql_ui_layout(ui, width, height);
ql_ui_invalidate(ui, list);       /* 让窗口知道这块要重画 */
```

`ql_ui_layout_dirty(ui)` 在结构变化后为 1，`ql_ui_layout()` 结束清零。
窗口没有事件时不会自己发现树变了，所以示例在每次操作后都显式重排。

---

## 4. 点击回调与选中

新行不会继承模板的节点级回调，clone 之后要重新绑：

```c
static void on_row(QLUIRoot *ui, QLUINodeRT *row, void *user)
{
    /* 手动维护选中态；List Widget 的 refresh 会在下一层补上 */
    ql_ui_node_set_state(ui, row, QL_UI_STATE_CHECKED, 1);
}

QLUINodeRT *row = ql_ui_node_create(ui, tpl, list, NULL);
ql_ui_set_node_click_cb(ui, row, on_row, NULL);
```

`destroy` 会把这个子树上的 click / key / value / pointer / hover / dialog
绑定一起清掉，不会留下指向死节点的回调。

> 如果行上绑了 Widget，**先 `ql_widget_destroy()` 再删节点**。
> Widget 的私有状态没法由 core 通用清理，这条是当前 P2 的边界。

---

## 5. 文本所有权

`create` 复制的是 `text` 指针。要给新行换文案时用 `ql_ui_set_text_copy()`：

```c
ql_ui_set_text_copy(ui, row, buf);   /* 字符串归 root，destroy 时释放 */
```

如果模板自己的文本也是 `set_text_copy()` 的，clone 会拿到独立副本，
删掉其中一份不会影响另一份。

---

## 6. 边界

- 每棵界面最多 `QL_CFG_UI_DYNAMIC_NODE_MAX` 个新槽位，用完返回 NULL；
- `destroy` 不自动销毁绑在上面的 Widget（见 §4）；
- List / Table 目前还是静态收集行指针，下一层会加 `refresh`，让官方控件
  也能直接吃动态行；
- `ql_ui_repeat()` 仍保留给“一次性铺开、之后不再建删”的静态列表。

---

## 7. 相关

- 模板实例化 `ql_ui_repeat()`：[QLUI API 手册](../手册/ui/QLUI%20API手册.html)
- 布局与脏区：[事件与交互](04_interaction.html)
- Widget 生态路线：[Widget 生态规划](../Widget生态规划.html)
