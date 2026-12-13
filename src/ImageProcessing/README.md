# 图片处理职责

- ImageScaler：无状态 QImage 算法。输入逻辑目标尺寸、DPR、Cover/Contain 与0～1裁切位置，输出携带 DPR 的图像。缩小始终使用 SmoothTransformation。
- ImageRenderCache：GUI线程使用的单图缓存，保存原图和一个 QPixmap 结果。原图更换会失效；尺寸、DPR、模式与位置相同时复用。没有网络、计时器或控件依赖。
- FImage：现有模糊、灰度和噪声滤镜包装。保留接口，保留 OpenCV.js 桥接代码并继续使用 #if 0 禁用；不管理显示缓存。
- 头像控件：负责100ms尺寸防抖、DPR事件和缓存绘制。
- BannerCarouselWidget：只将当前桌面/移动端、深浅色图片列表及播放可见性传给 QML，不持有图片、计时器或动画状态。
- BannerCarouselWidget 的私有 ImageProvider / ImageResponse：仅适配 Quick 的异步供图协议，通过 AppResources::requestImage(url, requester, false) 请求图片，接收 imageReady(QImage)，直接交给 Quick。ImageManager 通过 NetworkManager 下载图片并负责解码，AppResources 向控件转发结果。不使用 ImageRenderCache 或窗口尺寸预缩放。
- BannerCarousel.qml：管理两个 Image 的加载、轮播索引、预取和释放，执行 Cover 裁切、Ken Burns 运镜、交叉淡入淡出和主题遮罩。图源稳定，动画只更新变换/透明度；窗口和 DPR 改变不重新下载或生成 CPU 显示缓存。波浪和文字继续使用原 QWidget/Painter 实现。

Banner 首图静止、单图不轮播；多图每6秒切换，交叉淡入淡出1.2秒。运镜按图片索引选择放大（1.02→1.10）、右移（1.06倍、-1.5%→1.5%）、缩小（1.10→1.02）、左移（1.06倍、1.5%→-1.5%），时长7.2秒、CSS ease-out曲线。切换时重置旧图变换，透明度使用 Shirone 的 cubic-bezier(0.2,0,0,1)；淡出结束释放旧图，再加载下一张。正常播放时隐藏暂停动画，恢复继续；下一张未就绪时保留当前图。不区分首次加载或后续请求：收到空图统一清空轮播背景，停止动画及后续请求，不自动重试。源码 TODO 记录后续在整个 Banner 最顶层（覆盖文字及波浪）添加重新加载图标，仅用户左键单击后重新请求并重置轮播动画；此次只添加 TODO，不实现交互。浅/深色黑色遮罩分别为13.2%/24%。这些参数来自本地 Shirone 97d62800 的 BannerStage.astro 和 banner-animation.ts。

原始图片和纹理仍占用内存；取消预缩放不代表高DPR渲染或大原图没有成本。当前适配层使用原始图片像素，不使用 sourceSize 请求尺寸缩放，不在GUI线程进行裁切或重采样。Banner 路径从解码到 Quick 始终使用 QImage，不经过 QPixmap。

AppResources 统一提供 requestImage(url, requester, needPixmap=true, timeoutMs=10000)。网络下载始终异步。启用线程的 Qt 套件通过 QtConcurrent 在后台解码为 QImage。单线程 WASM 在下载完成的回调中直接解码。两条路径都在 GUI 线程先发送 imageReady(QImage)。needPixmap=false 到此结束；默认 true 则继续转换 QPixmap 并发送 pixmapReady(QPixmap)。仅当 Qt 启用线程且平台支持 ThreadedPixmaps 时，才将转换交给后台任务。单线程 WASM 和其他不满足条件的平台在 GUI 线程转换。两种结果按 imageReady、pixmapReady 的顺序交付，每次请求只下载和解码一次。请求者在解码期间销毁时丢弃结果。下载或解码失败统一发送空 QImage，needPixmap=true 时再发送空 QPixmap，不提供错误原因或独立失败信号，不自动重试。普通控件照常显示收到的图片，空图清除旧图并保留显示区域背景；源码 TODO 记录后续在中央添加左键单击重载图标，此次不实现重载交互。Quick 适配通过空图结束请求，QML 据此停止轮播。头像等控件的缓存缩放仍在 GUI 线程。

ThreadedPixmaps 检测使用 Qt6::GuiPrivate 的 QPA 接口，需要与 Qt 版本配套。已核对本机 Qt 6.12.1 的 QWindowsIntegration 和 QWasmIntegration 源码，两者均固定返回 true；这不是显卡或浏览器硬件能力。多线程 WASM 本身仍要求浏览器支持 SharedArrayBuffer 和跨源隔离。
