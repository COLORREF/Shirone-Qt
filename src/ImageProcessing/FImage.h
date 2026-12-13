#ifndef SHIRONE_QT_FIMAGE_H
#define SHIRONE_QT_FIMAGE_H
#include "Core/Defs.h"
#include <QImage>
#include <QtMath>

// ══════════════════════════════════════════════════════════════
//  WASM-only：OpenCV EM_JS 函数声明（已弃用 OpenCV.js，保留代码以备恢复）
// ══════════════════════════════════════════════════════════════
#if 0  // was: #ifdef __EMSCRIPTEN__ — OpenCV.js 声明（已禁用）
namespace WasmCV
{

    extern "C"
    {
    void gaussianBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);

    void horizontalGaussianBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);

    void verticalGaussianBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);

    void uniformBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);

    void horizontalUniforBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);

    void verticalUniforBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);

    void boxBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);

    void approxGaussianBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);

    void medianBlur_EMJS(uintptr_t bitsPtr, int type, int w, int h, int bytesPerLine, int kernel);
    } // extern "C"
} // namespace WasmCV
#endif // was: __EMSCRIPTEN__ — OpenCV.js 声明（已禁用）

class QString;
class QPixmap;

class FImage
{
public:
    FImage() = default;

    explicit FImage(const QString &fileName, const char *format = nullptr);

    explicit FImage(const QImage &image);

    explicit FImage(QImage &&other) noexcept;

    explicit FImage(const FImage &fimage);

    explicit FImage(FImage &&fimage) noexcept;

    FImage &operator=(const FImage &fimage);

    FImage &operator=(FImage &&fimage) noexcept;

    FImage &operator=(const QImage &qimage);

    FImage &operator=(QImage &&qimage) noexcept;

    operator QImage() const;

    // ── 跨平台接口 ──
    FImage &gaussianBlur(int radius = ImageDefaults::BlurRadius);       // 高斯模糊
    FImage &boxBlur(int radius = ImageDefaults::BlurRadius);            // 方框模糊（cv.boxFilter / 手动 box filter）
    FImage &approxGaussianBlur(int radius = ImageDefaults::BlurRadius); // 近似高斯模糊（3 趟 box filter 叠加）

    // #ifdef __EMSCRIPTEN__
    // ── 方向性模糊接口（全平台使用手动实现，不依赖 OpenCV.js） ──
    FImage &horizontalGaussianBlur(int radius = ImageDefaults::BlurRadius);

    FImage &verticalGaussianBlur(int radius = ImageDefaults::BlurRadius);

    FImage &uniformBlur(int radius = ImageDefaults::BlurRadius);

    FImage &horizontalUniforBlur(int radius = ImageDefaults::BlurRadius);

    FImage &verticalUniforBlur(int radius = ImageDefaults::BlurRadius);

    FImage &medianBlur(int radius = ImageDefaults::BlurRadius);

    // #endif

    FImage &impulseNoise(double noiseRatio = ImageDefaults::NoiseRatio); // 椒盐噪声
    FImage &greyScale();                                                 // 8bit 单通道灰度图

    [[nodiscard]] QPixmap toQPixmap() const;

    QImage &qImage()
    {
        return _qimage;
    }

private:
    QImage _qimage;

    // #ifdef __EMSCRIPTEN__
    //     static WasmCV::cv::Type toCvType(QImage::Format fmt);
    // #endif
    bool ensureProcessable();
};

#endif // SHIRONE_QT_FIMAGE_H
