# 本机 WASM 构建与静态预览

依赖路径在本机 `CMakeUserPresets.json` 中配置。CLion 中选择
`wasm-singlethread` 或 `wasm-multithread` profile，重新加载 CMake 并构建。
预览服务只读取 `run/server/www/`，无需原稿、配置编辑器或数据库。首次使用请在仓库根目录安装依赖，已有虚拟环境可跳过第一行。

```powershell
python -m venv run/server/.venv
.\run\server\.venv\Scripts\python -m pip install -r run/server/requirements.txt
```

服务仅监听本机回环地址。可用 `run/serve-wasm.ps1 -Port 8080` 指定其他端口，桌面客户端默认使用 8000。

```powershell
# 修改文章或静态配置后单独导出内容；C++/QML 构建不会执行此步骤。
.\run\server\.venv\Scripts\python.exe run/server/build_static.py --output run/server/www
.\run\serve-wasm.ps1
```

统一访问 http://127.0.0.1:8000/。桌面程序通过同一端口读取配置和媒体。
Flask 只提供静态资源，不提供首页业务 API。start_server.bat 也使用同一8000端口，
两种启动方式选一个即可。

CMake 的 WASM POST_BUILD 将带 `-singlethread` 或 `-multithread` 后缀的 JS/WASM
及 qtloader.js 复制到 `run/server/www/`。两种产物可同时存在，`wasm-build.json`
标识最后成功部署的版本，首页据此加载，不在标签页或控制台显示线程类型。
元数据带文件 SHA256，页面用其更新缓存版本。编译缓存仍分别保存在
`build/wasm-multithread`、`build/wasm-singlethread`，由所选 profile 决定。

公开 JSON 位于 `www/config/`，图片、字体在 `www/Images/`、`www/font/`。
生成脚本更新配置后即可预览；C++ 或内置资源变化需要重新编译。
最终静态托管仅发布 www/，不需要 Flask。多线程依赖安全上下文及 COOP/COEP，
本机 Flask 预览服务提供隔离头；GitHub Pages 的 Service Worker 隔离方案在
COLORREF.github.io 测试仓库中维护。

先前两种套件均通过本机 Edge 渲染、分类、分页测试。新增 SVG 波浪实验的测试结果
另见 banner-waves.md。编译时可选插件的 protoc 探测及 pthread+内存增长警告不影响
当前构建成功，但不代表多线程已带来业务性能收益。

QQuickWidget 轮播实验：背景 Quick 视图作为普通 QWidget 容器的独立底层子控件，
标题及 SVG 波浪由容器布局管理。桌面已使用真实图片完成 GPU 截图验证。
链接成功后自动将 JS/WASM/qtloader 复制到 run/server/www；默认构建还会执行
`deploy_wasm`，因此发布目录缺失文件时，即使没有重新链接也会补齐。
也可执行 `cmake --build build/wasm-multithread --target deploy_wasm` 单独同步。

CLion 中两个 WASM 运行配置的构建目标应选择 `deploy_wasm`，并绑定各自的
`wasm-singlethread` / `wasm-multithread` profile。该目标先增量构建应用，再始终
同步产物与 `wasm-build.json`。切换模式时不需要清理或完整重编译。
仅构建 `Shirone-Qt` 时，若源码没有变化，链接及 POST_BUILD 都会跳过；`ALL` 也不
表示它会随任意指定目标执行，因此不能依靠此入口切换当前发布版本。
