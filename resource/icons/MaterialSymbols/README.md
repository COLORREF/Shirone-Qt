# Material Symbols 图标

从本地 Shirone 使用的 `@iconify-json/material-symbols` 1.2.101 提取，仅导出 Qt 当前用到的图标。保留路径与 viewBox，外层添加 SVG 命名空间；lock-rounded、style-rounded 和 view-agenda-outline-rounded 按 Iconify 别名引用原始路径。

作者 Google，上游 https://github.com/google/material-design-icons ，许可 Apache-2.0，副本见 `../../licenses/MaterialSymbols/LICENSE`。Qt 枚举映射见 `src/Core/Defs.h` 的 `IconPaths`。运行时仅替换 currentColor 适配语义配色，不修改路径。
