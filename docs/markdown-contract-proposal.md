# 文章渲染架构与维护约定

本文记录从 `0f9f43e` 到正文协议第 1 版的设计决策。作者写法、可用标签和发布命令见[文章阅读页](markdown.md#支持边界与降级)。上游基准为 Shirone `15242f7`。参考项目不参与日常构建和测试。

## 1. 何时可以关闭一个问题

Shirone-Qt 是原生文章阅读器。生成器负责判断语义与组合是否合法，Qt 负责主题、断点、文字度量、可访问性和交互。通用网页布局、脚本运行时和上游新增特性不自动进入维护范围。

**判定缺陷的规则**如下。

| 观察到的现象 | 处理决定 |
| --- | --- |
| 合法输入在声明的位置丢文字、链接、标记或承诺的交互 | 功能缺陷，修复并补正例 |
| 范围外输入丢失可恢复的内容、没有规定的诊断、影响后文或拖垮生成 | 降级缺陷，修复公共降级路径并补反例 |
| 范围外输入已经按约定降级，有人要求还原布局、脚本或复杂交互 | 新能力提案，默认不排入缺陷修复 |
| 与参考网页的像素有差异 | 以本项目的可读性、主题、断点和交互验收。遮挡、无法操作、正文不可达仍算缺陷 |

例如，单元格里的嵌套表格漏了一个数字，修复终点是读者能按顺序读到这个数字。到此就可以关闭问题，无需给单元格再装一个完整阅读器。

## 2. 为什么问题会反复出现

在重构前的 60 个提交中，有 18 个 `feat(markdown)`、4 个 `feat(generator)`、12 个 `fix(markdown)` 和 6 个 `fix(generator)`。这是提交分类，不能据此推算缺陷数。表格的演进尤其有代表性。

- `f15d75d` 引入 HTML 的静态转换，`638c717` 增加合并单元格，`19c3a30` 增加图文混排。
- `e01c523` 修复跨段 HTML、换行与锚点，`2a06f2f` 和 `69ccc52` 又分别修改生成器和 Qt，保留列表与预格式文本。
- [表格转换器](../run/server/generator/html_tables.py)把块压成行内片段，在片段上附加 `blockBreak`、`listDepth`、`pre` 等信息。[Qt 单元格](../src/Widgets/Markdown/TableCell.cpp)再据此拆回多个段落。两端都要理解块的结构，稍有遗漏就会丢信息。

单一语法的正例无法检查组合中被舍弃的内容。下列最小案例来自重构前的调查，现已纳入回归测试。

| 输入 | 第 1 版应保证的结果 |
| --- | --- |
| `:::grid` 内为 A 图、说明、B 图 | 退回普通图文流，顺序不变，报告 `MD_GRID_MIXED`。纯图组仍使用网格 |
| 单元格内有 A、含 B 的内表、C | 内表按行列转为文本，A、B、C 各一次 |
| 单元格内的 `details` 包含标题和正文 | 整表按行保留块与折叠状态，默认收起的内容不进入自动摘要 |
| `<div>` 内的 `<pre>` 跨空行 | 直接保留预格式文字和换行，后续段落独立生成 |
| MDX 开头 `export const a = {` 未闭合 | 隔离不确定的声明，在空行后的井号标题恢复。不把声明当成公开代码 |
| `<ThirdParty title="Caption"/>` 单独成块或在句中 | 都显示静态标题并报告未知组件 |
| 缺失的 `@include` 或代码树目录 | 保留可见提示及本地诊断，不回显私有路径 |

## 3. 支持清单

[extensions.py](../run/server/generator/extensions.py) 登记扩展 ID、位置、输出、降级和可用属性，并给出容器与指令映射。语法和父子限制由解析代码实现。[扩展示例](../run/server/tests/test_extensions_contract.py)覆盖固定版本清单中的 23 项、34 种写法。示例验证输入到正文结构的转换，不承诺复现参考站点的运行时、所有可选参数或任意嵌套。

| 分组 | 参考清单中的 ID |
| --- | --- |
| 行内与引用 | `abbreviation`、`marker`、`spoiler`、`content-annotation`、`include` |
| 结构与交互 | `admonition`、`steps`、`collapse-panels`、`option-groups`、`fields` |
| 代码与排版 | `file-tree`、`code-tree`、`expressive-code`、`math`、`mermaid` |
| 图片与媒体 | `image-presentation`、`image-grid`、`github-card`、`audio-reader`、`youtube`、`bilibili`、`acfun`、`artplayer` |

普通 Markdown 由 [markdown-it-py 和插件](../run/server/generator/markdown_extensions.py) 解析。[HTML 转换器](../run/server/generator/html_content.py)按标签筛选属性，[表格转换器](../run/server/generator/html_tables.py)先验证矩形与合并关系，再尝试将所有单元格转换成受限行内内容。遇到不能平铺的子块时，直接复用已解析的原始块。

[MDX](../run/server/generator/mdx.py) 通过 Tree-sitter 读取 TSX 语法树。只对静态子集求值，导入路径、属性类型和布局令牌由 [mdx_props.py](../run/server/generator/mdx_props.py) 约束。为了兼容既有 Qt 控件，第 1 版仍传递白名单中的布局类名和表格行内布局标记。新增网页类名和样式表需要单独评审。

## 4. 生成和读取

```text
原稿 → 发布资格判断 → 展开片段并记录来源 → 解析与局部降级
                                           ├─ 自动摘要和字数
                                           └─ 公式、图表及代码排版 → 校验与序列化
正文 JSON → Markdown::Document（版本、封面与资源预算）→ 目录、排版、复制与交互
```

- [build.prepare](../run/server/generator/build.py) 排除草稿、隐藏及尚未发布的文章。加密文章不走正文解析、资源导入或正文发布。既有的首页隐藏规则、旧明文清理规则保持有效。导入图片按最终使用的 URL 筛选。
- [Article](../run/server/generator/article.py) 复用同一份片段展开结果和来源表。遇到可恢复的语法或组合错误，按原顺序保留能确认的正文、链接或替代文字，无法恢复的内容用局部提示代替。
- [可见文字提取](../run/server/generator/markdown_text.py) 遍历增强前的树。自动摘要遵守初始可见性，字数覆盖展开后可读的更多正文。排版环境变化不改变这两项结果。
- [可选排版](../run/server/generator/processing.py) 按批处理。高亮每批最多 128 段、超时 90 秒，图表和公式每批 32 项、超时 120 秒。失败项保留可复制的代码、Mermaid 或 LaTeX 原文。子进程不可用时，同类剩余批次也保留原文。
- [Report](../run/server/generator/diagnostics.py) 保存诊断编号、原始行、引用链和处理说明，不进入正文 JSON 或内容哈希。捕获到解析器内部异常时，`prepare` 可在内存中保留占位和 `MD_INTERNAL` 诊断供预览。`publication` 在写入前拒绝发布这一批结果，普通模式同样生效。严格模式还会拦截[可恢复的诊断](markdown.md#检查文章)。

### 第 1 版协议

```json
{
  "schemaVersion": 1,
  "blocks": [
    {"type": "paragraph", "spans": [{"text": "正文"}]}
  ]
}
```

`cover` 是可选图片对象。生成器在排版后用 [validate_article](../run/server/generator/contract.py) 递归检查正文协议，包括块与行内项的结构、表格合并范围、资源地址和 MDX 属性。序列化拒绝非有限数。协议校验失败时报告原稿文件和出错字段路径（如 `$.blocks[1].columns`），不写入站点。`body_url` 的版本号由校验后的正文 JSON 计算，发布时直接写入这份 JSON。

[Document](../src/Widgets/Markdown/Document.cpp) 对无版本和第 1 版正文使用同一条读取路径。缺少 `blocks` 数组时文章页提供重试，未知版本提示升级。封面转为首个图片块，预算内的原始正文块由目录和阅读器共享。Qt 不重复判断作者语法或组件组合是否合法。

- 生成端限制引用、代码树、组件展开和排版任务。[表格](../run/server/generator/html_tables.py)最多 128 列、2048 行、展开后 16384 格，单元格列表最多 8 层。
- Qt 在解析 JSON 后、创建控件前计算预算。上限为 4096 个顶层块（含封面）、8192 个计入预算的结构项、262144 个 JSON 值，嵌套深度上限为 64。单个字符串值最多 524288 个 UTF-16 单元，总计 4194304 个。超限时显示限制提示。这些检查不限制原始网络响应的长度。
- [布局与控件](../src/Widgets/Markdown/Layout.cpp) 在使用资源、索引和尺寸时按需检查。未知块、行内项或 MDX 组件只显示明确公开的纯文本 `fallbackText`（最多 4096 个 UTF-16 单元），缺省时显示占位，不猜测其他字段或子节点的内容。
- 新能力优先复用已有基础块。确需新节点时提供可公开的静态读法并先升级客户端。改变已有字段语义或主版本前，必须用旧正文、新正文、未知版本和损坏节点验证兼容性。回滚应根据当前允许公开的原稿重新生成，避免恢复已经下架的明文。

## 5. 如何验收

### 生成器与全站

在 `run/server/` 的 Python 虚拟环境中执行，排版依赖见[写作手册](markdown.md#生成依赖数学公式与-mermaid)。

```sh
python -m pip install -r requirements-generator.txt
npm ci --ignore-scripts
python -B -X utf8 -m unittest discover -s tests
python -B -X utf8 -m generator.build --check --strict-markdown
```

[持续集成](../.github/workflows/markdown.yml) 运行上述命令。严格预检检查诊断与生成错误。生成日期随站点时区变化，因此有文件变化不等于检查失败。反例在测试中明确断言诊断和可读结果。加入新能力时补充合法写法、位置或参数错误、相邻内容和可选依赖故障的测试。

### Qt 与 WASM

在有 C++20 和桌面 Qt 开发环境的仓库根目录执行。让 CMake 能找到 Qt，确保测试进程能加载 Qt 库和离屏平台插件。

```sh
cmake --preset desktop-msvc -DSHIRONE_BUILD_TESTS=ON
cmake --build build/desktop-msvc
ctest --test-dir build/desktop-msvc --output-on-failure --no-tests=error
```

[Qt 离屏测试](../tests/qt/Contract.cpp) 根据站点索引核对所有公开正文的版本号，以旧版与第 1 版分别解码，检查两种宽度下的布局、目录锚点、键盘操作、复制结果、异常输入和超限行为。Python 与 Qt 共用[图组样例](../run/server/tests/fixtures/grid.json)，手写期望顺序，不能由待测提取器生成自己的期望值。

使用[统一测试入口](../tests/run.py) 时，在仓库根目录执行 `python -B tests/run.py --only desktop --build` 即可完成上述步骤。媒体交互、显示设置和正文测试共用桌面程序的编译对象。

按 [WASM 构建说明](wasm.md) 准备工具链后，执行 `python -B tests/run.py --only singlethread --build` 或把套件名换为 `multithread`。测试会检查发布清单、响应头、媒体分段读取，然后启动临时预览服务。[浏览器用例](../tests/wasm.mjs) 检查首页打开文章、移动端深链与主题切换、视频预加载、点击、滚动和离页释放。平台 iframe 由本地响应模拟，测试无需访问第三方平台。

升级参考版本时，先对比扩展清单，再决定是否新增能力。复核迁移时比较原有块树、封面、锚点、链接、摘要、字数和发布清单。范围外写法已按约定保留可读内容、告知作者且不影响后文时，可以关闭兼容问题。
