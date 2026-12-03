# QLGL 图标集

24×24、单色、只取 alpha 的 SVG，配合 `mask-image` 使用：

```css
.icon {
  width: 16px;
  height: 16px;
  background-color: #1F2328;
  mask-image: url(check.svg);
}
.icon.on { background-color: #0969DA; }
```

安装后位于 `<prefix>/share/qlgl/icons/`；也可以把需要的 SVG 复制到
应用自己的 `assets/`，`qltext` 会在构建期把它们编进文档。

包含：plus / minus / check / close / chevron-{up,down,left,right} /
search / menu / info / warning / user / settings。
