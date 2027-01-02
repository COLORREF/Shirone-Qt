// 浏览器负责传输和进度，Qt 只消费原始字节。资源路径与 Qt 端共用同一套站点相对路径。
async function download(path, version, signal, consume) {
    const url = new URL(path, document.baseURI);
    if (version) url.searchParams.set('v', version);
    const controller = new AbortController();
    const abort = () => controller.abort();
    signal.addEventListener('abort', abort);
    let timer;
    // 只对没有数据到达的时间设限，持续传输的大字体不受总耗时限制。
    function watchTransfer(active = true) {
        clearTimeout(timer);
        if (active) timer = setTimeout(abort, 60000);
    }
    try {
        watchTransfer();
        const response = await fetch(url, {
            signal: controller.signal,
            cache: version ? 'default' : 'no-cache'
        });
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        return await consume(response, watchTransfer);
    } catch (error) {
        const reason = controller.signal.aborted ? '下载超时' : error.message;
        throw new Error(`${path}\n${reason}`, {cause: error});
    } finally {
        clearTimeout(timer);
        signal.removeEventListener('abort', abort);
    }
}

function loadScript(build, signal) {
    return new Promise((resolve, reject) => {
        const script = document.createElement('script');
        const cancel = () => {
            clearTimeout(timer);
            script.remove();
            reject(new Error(`无法加载 ${build.stem}.js`));
        };
        const timer = setTimeout(cancel, 60000);
        signal.addEventListener('abort', cancel, {once: true});
        script.src = `${build.stem}.js?v=${build.js_sha256}`;
        script.onload = () => {
            clearTimeout(timer);
            signal.removeEventListener('abort', cancel);
            resolve();
        };
        script.onerror = cancel;
        document.head.appendChild(script);
    });
}

function compileApplication(build, signal, progress) {
    const name = build.stem + '.wasm';
    const total = build.wasm_bytes;
    progress('wasm', '正在下载应用', name, 0, total);
    return download(name, build.wasm_sha256, signal, async (response, watchTransfer) => {
        if (!window.TransformStream || !WebAssembly.compileStreaming) {
            watchTransfer(false);
            return WebAssembly.compile(await response.arrayBuffer());
        }

        // Fetch 返回解压后的字节，压缩响应的 Content-Length 不能用作分母。
        let received = 0;
        const stream = response.body.pipeThrough(new TransformStream({
            transform(chunk, controller) {
                watchTransfer();
                received += chunk.byteLength;
                progress('wasm', '正在下载应用', name, received, total);
                controller.enqueue(chunk);
            },
            flush() {
                watchTransfer(false);
                progress('compile', '正在编译应用', name);
            }
        }));
        return WebAssembly.compileStreaming(new Response(stream, {
            headers: {'Content-Type': 'application/wasm'}
        }));
    });
}

async function createRuntime(build, signal, {screen, progress, onUiReady, showError}) {
    if (!['singlethread', 'multithread'].includes(build.variant)
        || build.stem !== `Shirone-Qt-${build.variant}`)
        throw new Error('无效的 WASM 构建信息');
    if (build.variant === 'multithread') {
        if (!window.isSecureContext)
            throw new Error('多线程 WASM 需要安全上下文。手机通过局域网 IP 访问 HTTP 不满足条件，请使用手机信任的 HTTPS 地址。');
        if (!window.crossOriginIsolated)
            throw new Error('跨源隔离未生效。请检查 COOP、COEP 响应头和浏览器兼容性。');
        if (typeof SharedArrayBuffer !== 'function')
            throw new Error('当前浏览器未开放 SharedArrayBuffer，无法运行多线程 WASM。');
    }

    const binary = compileApplication(build, signal, progress).then(module => {
        progress('script', '正在加载启动脚本', build.stem + '.js');
        return module;
    });
    const [module] = await Promise.all([binary, loadScript(build, signal)]);
    progress('runtime', '正在启动 Qt');
    return qtLoad({
        noInitialRun: true,
        onResourceError: file => showError(file + '\n配置解析或字体注册失败，请检查资源后重新加载。'),
        onUiReady,
        qt: {
            module,
            entryFunction: window.Shirone_Qt_entry,
            containerElements: [screen],
            onExit({code, text}) {
                const status = code === undefined ? '' : `，退出码 ${code}`;
                showError('Qt WebAssembly 已退出' + status + (text ? '\n' + text : ''));
            }
        }
    });
}

// startupBuffer 借出 QByteArray 的可写视图。WASM 堆扩容可能使旧视图失效。
async function writeResource(instance, body, file, report) {
    const reader = body.getReader();
    let view;
    let capacity = file.size || 0;
    let offset = 0;
    for (;;) {
        const {done, value} = await reader.read();
        if (done) break;
        const end = offset + value.byteLength;
        if (end > capacity) capacity = Math.max(end, capacity * 2);
        if (capacity > 0x7fffffff) throw new Error('资源过大');
        if (!view || view.byteLength < capacity)
            view = instance.startupBuffer(file.path, capacity);
        view.set(value, offset);
        offset = end;
        report(offset);
    }
    // 外链字体可能没有预知长度。Qt 只读取实际收到的字节。
    if (!offset) throw new Error('资源为空');
    if (offset !== capacity) instance.startupBuffer(file.path, offset);
}

async function loadResources({configs, fonts}, runtime, signal, progress) {
    // 先让第一个字体和配置与应用并行请求，给应用脚本和 WASM 留出连接。
    const queue = [...fonts.slice(0, 1), ...configs, ...fonts.slice(1)];
    function report(active) {
        const files = configs.some(file => !file.done) ? configs : fonts;
        const current = files.includes(active) ? active : files.find(file => !file.done);
        if (!current) return;
        const done = files.filter(file => file.done).length;
        const received = files.reduce((sum, file) => sum + (file.received || 0), 0);
        const total = files.every(file => file.size) ? files.reduce((sum, file) => sum + file.size, 0) : 0;
        const label = files === configs ? '正在加载配置' : '正在加载字体';
        const detail = total ? label + ' · ' + done + ' / ' + files.length : label;
        progress(files === configs ? 'config' : 'fonts', detail, current.path.split('/').pop(),
                 received, total, done, files.length);
    }

    async function worker() {
        while (queue.length && !signal.aborted) {
            const file = queue.shift();
            await download(file.path, file.version, signal, async (response, watchTransfer) => {
                // 保留响应流，等 Emscripten 就绪后逐块写入，不在 JS 中拼接整份文件。
                watchTransfer(false);
                const instance = await runtime;
                watchTransfer();
                await writeResource(instance, response.body, file, received => {
                    watchTransfer();
                    file.received = received;
                    report(file);
                });
                file.done = true;
                report();
            });
        }
    }
    await Promise.all([runtime.then(() => report()), ...Array.from({length: 4}, worker)]);
}

export async function startApplication(ui) {
    const controller = new AbortController();
    const {signal} = controller;
    const manifest = path => download(path, null, signal, response => response.json());
    ui.progress('manifest', '正在读取启动清单', 'wasm-build.json · startup.json');
    try {
        const runtime = manifest('wasm-build.json').then(build => createRuntime(build, signal, ui));
        const resources = manifest('startup.json').then(files => loadResources(files, runtime, signal, ui.progress));
        const [instance] = await Promise.all([runtime, resources]);
        ui.progress('init', '正在初始化页面');
        // 与 qtloader.js 一致，Qt 交还事件循环时抛出的 unwind 属于正常启动。
        try {
            instance.callMain([]);
        } catch (error) {
            if (error !== 'unwind') throw error;
        }
    } catch (error) {
        controller.abort();
        throw error;
    }
}
