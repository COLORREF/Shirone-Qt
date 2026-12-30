#if defined(_WIN32) && defined(_MSC_VER)
#include <windows.h>
#include <shobjidl_core.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.Foundation.h>
#endif
#include "PlatformShare.h"
#include <QApplication>
#include <QClipboard>
#include <QFileDialog>

#ifdef Q_OS_WASM
#include <emscripten.h>
#include <QPointer>

namespace
{
    QPointer<QWidget> recipient;
    std::function<void(bool)> onFinished;
    unsigned request = 0;

    unsigned beginRequest(QWidget *owner, std::function<void(bool)> callback)
    {
        recipient = owner;
        onFinished = std::move(callback);
        return ++request;
    }
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void articleShareFinished(unsigned id, int failed)
{
    if (id != request)
        return;
    auto notify = std::move(onFinished);
    if (recipient && notify)
        notify(!failed);
}

// clang-format off
EM_JS(int, hasWebShare, (), {
    return typeof navigator.share === 'function';
});

EM_JS(void, copyPage, (const char *url, unsigned id), {
    const text = UTF8ToString(url);
    if (!navigator.clipboard) {
        _articleShareFinished(id, 1);
        return;
    }
    navigator.clipboard.writeText(text).then(() => _articleShareFinished(id, 0),
        () => _articleShareFinished(id, 1));
});

EM_JS(void, sharePage, (const char *title, const char *url, unsigned id), {
    const data = { title: UTF8ToString(title), url: UTF8ToString(url) };
    navigator.share(data).then(() => _articleShareFinished(id, 0),
        error => _articleShareFinished(id, error.name !== 'AbortError'));
});

EM_JS(void, downloadPng, (const char *data, int size, const char *name), {
    const blob = new Blob([HEAPU8.slice(data, data + size)], {type: 'image/png'});
    const link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = UTF8ToString(name);
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 1000);
});
// clang-format on
#endif

namespace ArticleEnd
{
    void copyUrl(QWidget *owner, const QUrl &url, std::function<void(bool)> completed)
    {
#ifdef Q_OS_WASM
        copyPage(url.toEncoded().constData(), beginRequest(owner, std::move(completed)));
#else
        Q_UNUSED(owner)
        const auto text = url.toString(QUrl::FullyEncoded);
        QApplication::clipboard()->setText(text);
        completed(QApplication::clipboard()->text() == text);
#endif
    }

    void savePoster(QWidget *owner, const QByteArray &png, const QString &fileName)
    {
#ifdef Q_OS_WASM
        Q_UNUSED(owner)
        downloadPng(png.constData(), png.size(), fileName.toUtf8().constData());
#else
        QFileDialog::saveFileContent(png, fileName, owner);
#endif
    }

    bool canShare()
    {
#ifdef Q_OS_WASM
        return hasWebShare();
#elif defined(Q_OS_WIN) && defined(_MSC_VER)
        return bool(
            winrt::try_get_activation_factory<winrt::Windows::ApplicationModel::DataTransfer::DataTransferManager,
                                              IDataTransferManagerInterop>());
#else
        return false;
#endif
    }

    void share(QWidget *owner, const QString &title, const QUrl &url, std::function<void()> failed)
    {
#ifdef Q_OS_WASM
        const auto id = beginRequest(owner, [failed = std::move(failed)](bool ok) {
            if (!ok)
                failed();
        });
        sharePage(title.toUtf8().constData(), url.toEncoded().constData(), id);
#elif defined(Q_OS_WIN) && defined(_MSC_VER)
        using namespace winrt::Windows::ApplicationModel::DataTransfer;
        try
        {
            const auto hwnd = reinterpret_cast<HWND>(owner->window()->winId());
            const auto interop = winrt::get_activation_factory<DataTransferManager, IDataTransferManagerInterop>();
            DataTransferManager manager{nullptr};
            winrt::check_hresult(
                interop->GetForWindow(hwnd, winrt::guid_of<DataTransferManager>(), winrt::put_abi(manager)));
            // 系统在选择分享目标后才索取内容，订阅随当前分享控件释放。
            delete owner->findChild<QObject *>("windowsShare", Qt::FindDirectChildrenOnly);
            auto *session = new QObject(owner);
            session->setObjectName("windowsShare");
            auto token = manager.DataRequested([title, url](auto &&, const DataRequestedEventArgs &args) {
                auto data = args.Request().Data();
                data.Properties().Title(winrt::hstring(title.toStdWString()));
                data.SetWebLink(
                    winrt::Windows::Foundation::Uri(winrt::hstring(url.toString(QUrl::FullyEncoded).toStdWString())));
            });
            QObject::connect(session, &QObject::destroyed, [manager, token] { manager.DataRequested(token); });
            winrt::check_hresult(interop->ShowShareUIForWindow(hwnd));
        }
        catch (const winrt::hresult_error &)
        {
            failed();
        }
#else
        Q_UNUSED(owner)
        Q_UNUSED(title)
        Q_UNUSED(url)
        failed();
#endif
    }
} // namespace ArticleEnd
