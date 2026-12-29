# Qt Multimedia 6.12.1 的 WebAssembly 补丁

补丁基于 [qtmultimedia v6.12.1](https://code.qt.io/cgit/qt/qtmultimedia.git/tree/?h=v6.12.1)。构建由 [WasmMultimedia.cmake](../../../cmake/WasmMultimedia.cmake) 管理。日常开发直接使用原有的 WASM 预设，详见[构建与测试说明](../../../docs/wasm.md#正文音视频)。

## 修改范围

- `qwasmvideooutput.cpp` 和私有头文件负责视频。对 WebCodecs 明确请求 RGBA，遇到返回多平面数据的浏览器，按实际格式构造帧。没有 WebCodecs 的浏览器通过画布取帧。用浏览器的媒体就绪状态控制播放，允许缓冲状态下继续取帧。关闭时清空媒体来源，暂停及自然结束时避免意外重新加载。视频元素启用行内播放。
- 画布取帧时使用透明且不接收指针事件的视频元素。Windows 版 WebKit 从 `display: none` 的视频只能读到透明像素。iOS 上仅摄像头模式读取视频轨道和方向，避免普通 URL 的 `srcObject` 为空时中断取帧。
- 同时比较时间戳与帧计数，避免在高刷新率屏幕上反复复制同一帧。Firefox 的连续帧可能具有相同时间戳，Edge 对隐藏视频的帧计数可能批量更新。单独依赖其中一项都可能漏帧。
- `qwasmaudiooutput.cpp` 在释放时停止并移除音频元素，修正静音属性名。
- `qwasmmediadevices.cpp` 保留默认输出并异步枚举设备，避免 Firefox 在文章首次播放时要求用户选择输出设备。`qwasmaudiodevice.cpp` 在 Web Audio API 不可用时跳过采样率探测。

## 升级检查

1. 比较新版本与[像素格式修正](https://code.qt.io/cgit/qt/qtmultimedia.git/commit/?id=4cb32032acc68a4e0e6d9bd6bc594f4476db80ac)和 [6.12 分支后续提交](https://code.qt.io/cgit/qt/qtmultimedia.git/commit/?h=6.12&id=b077b6437ce3542346b1f74f84b8566d32d46310)。新版本的抓帧逻辑可能已经移到 `QWasmVideoFrameGrabber`。逐项复测后删除已由上游解决的补丁。
2. 按新版本建立目录，更新 CMake 的版本、官方归档 URL 和 SHA-256。保留上游源文件中的版权和许可声明。
3. 分别用单线程和多线程构建，从空构建目录及已有目录验证首次构建和增量构建。验证多种浏览器的画面、续播、跳转、静音、全屏、播放结束、失败重试和资源释放。对比浏览器解码与 Qt 取帧，确认两者都在推进。
