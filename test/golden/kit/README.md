# Widget Kit golden 基线

`test_kit_golden` 用 `example/51_widget_gallery` 的真实页面，把每个官方控件
按节点裁剪成一张图，light/dark 各一份。

- 文件名：`<控件>_<light|dark>.qlg`
- 格式：与 `test/golden` 相同的 `QLG1` RLE（无外部依赖）
- 字体：测试强制使用内置位图字体，跨平台基线共用一份
- 重建：`QLGL_GOLDEN_UPDATE=1 ./test_kit_golden`（确认画面无误后再提交）
- 对比：单通道差 ≤ 12 且超差像素 ≤ 0.5%；`QLGL_GOLDEN_EXACT=1` 可全严格
- 人工看：`QLGL_GOLDEN_PPM=1 ./test_kit_golden` 会在当前目录写 PPM
