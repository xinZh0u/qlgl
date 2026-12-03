# 安装后的 Widget Kit：源码树外也能用

<img src="../img/52-installed-kit.png" alt="安装后的 Widget Kit" width="520">

完整工程：`example/52_installed_kit`

教程 28 讲了 `qlgl::qlgl` 怎么装、怎么接。这一篇补上 **Widget 层**：
装完之后，外部工程同样能拿到官方 Kit、manifest 生成器和 `ql_widget_package()`，
不需要把 qlgl 源码树加进自己的工程。

---

## 1. 安装

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cmake --install build --prefix /usr/local
```

Widget 相关的文件：

| 路径 | 内容 |
|---|---|
| `<prefix>/include/ql_kit.h` | 官方 Kit 的公开头文件 |
| `<prefix>/lib/libqlkit.a` | 25 个控件的静态库 |
| `<prefix>/lib/cmake/qlgl/qlglTargets.cmake` | 导出 `qlgl::qlgl` 与 `qlgl::qlkit` |
| `<prefix>/lib/cmake/qlgl/qlglWidget.cmake` | `ql_widget_package()` 的实现 |
| `<prefix>/lib/pkgconfig/qlkit.pc` | pkg-config 元数据 |
| `<prefix>/share/qlgl/tools/qlwidget.py` | manifest 生成器 |

如果安装时用了 `-DQLGL_BUILD_WIDGETS=OFF`，`qlkit` 相关的文件不会出现，
`qlgl::qlkit` 也不存在。

---

## 2. CMake：`find_package` + `qlgl::qlkit`

```cmake
cmake_minimum_required(VERSION 3.16)
project(myapp C)

find_package(qlgl REQUIRED)

add_executable(myapp main.c)
target_link_libraries(myapp PRIVATE qlgl::qlkit)
```

```c
#include <qlgl/qlgl.h>
#include <ql_kit.h>          /* 注意：在 include/ 根下，不在 qlgl/ 下 */

int main(void)
{
    qlgl_init();
    ql_kit_register_all();

    QLUIRoot *ui = ql_ui_load_html_file("index.html", "style.css");
    QLWidget *btn = ql_widget_bind(ui, "hello");
    /* … */
}
```

`qlgl::qlkit` 已经带上了 `qlgl::qlgl` 的 include、能力宏和传递依赖，
不用再手动写 `qlgl::qlgl`。

### 生成式 typed API

`qlwidget.py` 现在会为每个 manifest 生成 `<c_name>_api.h`。官方 Kit 的
typed 头文件装在 `<prefix>/include/qlgl/widgets/`：

```c
#include <qlgl/widgets/button_api.h>

ql_kit_button_t *btn = ql_kit_button_bind(ui, "hello");
ql_kit_button_set_label(btn, "保存");
ql_kit_button_on_click(btn, on_save, NULL);
```

它只是 `QLWidget *` 的薄封装（`typedef QLWidget ql_kit_button_t`），没有第二套
运行时；第三方包的 `<stem>_api.h` 生成在自己的 build 目录，随包的 include 路径走。

---

## 3. 外部工程生成 manifest

`qlglConfig.cmake` 会设置 `QLGL_WIDGET_TOOL` 并 include `qlglWidget.cmake`，
所以 `find_package(qlgl)` 之后就能直接用：

```cmake
# packages/pill/manifest.json 是纯模板包（没有 C 行为）
ql_widget_package(qlx_demo_pill
    MANIFESTS ${CMAKE_CURRENT_SOURCE_DIR}/packages/pill/manifest.json)

add_executable(myapp main.c)
target_link_libraries(myapp PRIVATE qlgl::qlkit qlx_demo_pill)
```

生成物落在**调用处的 build 目录**：

```
<your-build>/pill_manifest.c
<your-build>/pill_manifest.h
```

`qlx_demo_pill` 的 PUBLIC include 目录已经包含这个 build 目录，所以：

```c
#include <ql_kit.h>
#include "pill_manifest.h"

if (qlx_demo_pill_register() != QL_OK) { /* … */ }
```

带 C 行为的包和教程 30 完全一样，只是多给一个 `SOURCES`：

```cmake
ql_widget_package(qlx_rating
    MANIFESTS packages/rating/manifest.json
    SOURCES   packages/rating/rating.c)
target_include_directories(qlx_rating PUBLIC packages/rating)
```

> `ql_widget_package()` 在源码树内和安装后是**同一份实现**
> （`cmake/QLWidgetPackage.cmake`），只有 `qlwidget.py` 的路径来源不同：
> 源码树里是 `tools/qlwidget/`，安装后是 `<prefix>/share/qlgl/tools/`。

---

## 4. pkg-config

```bash
export PKG_CONFIG_PATH=$HOME/opt/qlgl/lib/pkgconfig
cc main.c $(pkg-config --cflags --libs qlkit) -o myapp
```

`qlkit.pc` 通过 `Requires: qlgl` 把核心库、能力宏和平台依赖一起带上，
所以不需要同时写 `qlgl`。纯核心工程仍然用 `pkg-config --libs qlgl`。

---

## 5. 跑一遍外部示例

示例工程自带 `CMakeLists.txt`，**不参与 qlgl 主构建**：

```bash
cmake --install build --prefix /tmp/qlgl-install

cmake -S example/52_installed_kit -B /tmp/build52 \
      -DCMAKE_PREFIX_PATH=/tmp/qlgl-install
cmake --build /tmp/build52 -j6
/tmp/build52/installed_kit
```

它做了三件事：

1. `find_package(qlgl REQUIRED)`；
2. 链接 `qlgl::qlkit`，模板里直接写 `.ql-button` / `.ql-switch` / `.ql-toast`；
3. 用安装后的 `ql_widget_package()` 给本地 `packages/pill` 生成 manifest。

运行后点按钮弹 Toast，开关控制 2 秒自动收起。

---

## 6. 边界

- 仍然是**构建期**：`qlwidget.py` 只生成 C 表，不做运行期插件；
- 安装的是静态库；交叉编译时用目标平台的 `CMAKE_INSTALL_PREFIX`；
- `ql_widget_package()` 生成的头文件放在消费方的 build 目录，
  不会装进 `<prefix>`；
- 不做包管理：这里只是标准 `install` / `pkg-config` / CMake export，
  不是 vcpkg/Conan 那种依赖解析。

---

## 7. 相关

- 核心库的安装与三种接法：[在自己的工程里用 QLGL](28_your_project.html)
- Widget 契约与 manifest：[Widget 统一契约](../Widget统一契约.html)
- 第三方包示例：[第三方 Widget 包](30_third_party_widget.html)
