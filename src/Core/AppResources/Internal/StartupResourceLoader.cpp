#include "StartupResourceLoader.h"
#include <utility>

#ifdef Q_OS_WASM
#include <QHash>
#include <emscripten/bind.h>

namespace
{
    // 在 Qt main() 之前由加载页填充。字节由 QByteArray 持有，JS 只借用其内存视图。
    QHash<QString, QByteArray> startupFiles;

    emscripten::val startupBuffer(const std::string &path, int size)
    {
        auto &bytes = startupFiles[QString::fromStdString(path)];
        bytes.resizeForOverwrite(size);
        auto *data = reinterpret_cast<unsigned char *>(bytes.data());
        return emscripten::val(emscripten::typed_memory_view(bytes.size(), data));
    }

    EMSCRIPTEN_BINDINGS(shirone_startup)
    {
        emscripten::function("startupBuffer", &startupBuffer);
    }
}
#else
#include "Core/NetworkManager/NetworkManager.h"
#endif

void StartupResourceLoader::load(const QUrl &baseUrl, const QStringList &paths, int timeoutMs, Accept accept)
{
    _pending = int(paths.size());
    if (!_pending)
    {
        emit ready();
        deleteLater();
        return;
    }

    const auto receive = [this, accept = std::move(accept)](int index, const QString &path, const QByteArray &bytes) {
        if (bytes.isEmpty() || !accept(index, bytes))
        {
            emit failed(path);
            deleteLater();
            return false;
        }
        if (--_pending == 0)
        {
            emit ready();
            deleteLater();
        }
        return true;
    };

#ifdef Q_OS_WASM
    Q_UNUSED(baseUrl)
    Q_UNUSED(timeoutMs)
    // 和桌面请求一样异步交付，避免在主窗口构造期间递归初始化界面。
    QMetaObject::invokeMethod(this, [paths, receive] {
        for (int i = 0; i < paths.size(); ++i)
        {
            const auto &path = paths.at(i);
            if (!receive(i, path, startupFiles.take(path)))
            {
                startupFiles.clear();
                return;
            }
        }
    }, Qt::QueuedConnection);
#else
    auto *batch = new QObject(this);
    for (int i = 0; i < paths.size(); ++i)
    {
        const auto &path = paths.at(i);
        NetworkManager::instance().get(baseUrl.resolved(QUrl(path)), batch,
                                      [batch, i, path, receive](const QByteArray &data) {
            if (!receive(i, path, data))
                delete batch; // 取消同批余下的请求
        }, timeoutMs);
    }
#endif
}
