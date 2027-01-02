// 从仓库根目录运行 node tests/wasm.mjs http://127.0.0.1:8000/ [singlethread|multithread]
import {strict as assert} from 'node:assert';
import {createRequire} from 'node:module';

const require = createRequire(new URL('../run/server/package.json', import.meta.url));
const {chromium} = require('playwright-core');
const site = new URL(process.argv[2] ?? 'http://127.0.0.1:8000/');
const expected = process.argv[3];
assert(['localhost', '127.0.0.1', '[::1]'].includes(site.hostname), '请使用本机预览服务');
const channel = process.env.SHIRONE_BROWSER || (process.platform === 'win32' ? 'msedge' : 'chrome');
const software = process.env.SHIRONE_SOFTWARE_GL !== '0';
const args = software ? ['--use-angle=swiftshader', '--disable-accelerated-video-decode'] : [];
const browser = await chromium.launch({channel, chromiumSandbox: true, args});

// Qt 绘制在画布中。按实际资源和界面状态等待，避免依赖特定机器的启动速度。
async function scenario(name, width, height, run, colorScheme = 'light') {
    const page = await browser.newPage({viewport: {width, height}, deviceScaleFactor: 1, colorScheme});
    const errors = [];
    const requests = [];
    page.on('pageerror', error => errors.push(error.message));
    page.on('response', response => {
        const url = new URL(response.url());
        if (url.origin !== site.origin) return;
        requests.push(url.pathname);
        if (response.status() >= 400) errors.push(`${response.status()} ${url.pathname}`);
    });
    await page.route('**/*', route => {
        const url = new URL(route.request().url());
        return url.origin === site.origin || !url.protocol.startsWith('http') ? route.continue() : route.abort();
    });
    try {
        await run(page);
        assert.deepEqual(errors, []);
        assert(await page.locator('#screen').isVisible(), await page.locator('#qtstatus').textContent());
        console.log(`通过 ${name} (${width}×${height})`);
    } catch (error) {
        throw new Error([name, ...errors, error.message, '最近请求 ' + requests.slice(-8).join(' ')].join('\n'),
                        {cause: error});
    } finally {
        await page.close();
    }
}

function responseFor(page, path) {
    const pathname = new URL(path, site).pathname;
    return page.waitForResponse(response => new URL(response.url()).pathname === pathname && response.ok());
}

async function open(page, query = '') {
    await page.goto(new URL(query, site).href, {waitUntil: 'domcontentloaded'});
    await page.locator('#screen:visible, #qtstatus.is-error').first().waitFor({timeout: 60000});
    assert(await page.locator('#screen').isVisible(), await page.locator('#qtstatus').textContent());
}

// 只暂停第一次匹配的请求，重试、刷新和多余请求仍走真实服务。
async function holdOnce(page, matches, resume = route => route.continue()) {
    let release;
    const gate = new Promise(resolve => { release = resolve; });
    await page.route(matches, async route => {
        await gate;
        await resume(route);
    }, {times: 1});
    return release;
}

async function home(page) {
    const requests = [];
    page.on('request', request => requests.push(new URL(request.url())));
    // 保持 WASM 请求未完成，验证配置和字体的下载不依赖 Qt 启动。
    const release = await holdOnce(page, url => url.pathname.endsWith('.wasm'));
    const resources = responseFor(page, 'startup.json').then(response => response.json());
    const parallel = resources.then(({configs, fonts}) => Promise.all(
        [configs[0], fonts[0]].filter(Boolean).map(({path}) => {
            const {pathname} = new URL(path, site);
            const matches = url => url.pathname === pathname;
            return requests.some(matches) || page.waitForRequest(request => matches(new URL(request.url())));
        })
    )).finally(release);
    const [manifest, index, music] = await Promise.all([
        responseFor(page, 'wasm-build.json'), responseFor(page, 'config/posts.json'),
        responseFor(page, 'config/music.json'), parallel, open(page)
    ]);
    const {variant, stem} = await manifest.json();
    if (expected) assert.equal(variant, expected);
    assert.equal(stem, `Shirone-Qt-${variant}`);
    if (variant === 'multithread') assert(await page.evaluate(() => window.crossOriginIsolated));
    console.log(`WASM ${variant}`);

    // 以文章卡片自己的封面完成加载为准，横幅请求的时机和配色均与卡片无关。
    const [first] = await index.json();
    if (first.cover_url && new URL(first.cover_url, site).origin === site.origin)
        await page.waitForFunction(path => performance.getEntriesByType('resource').some(entry =>
            new URL(entry.name).pathname === path), new URL(first.cover_url, site).pathname);
    await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
    const modules = requests.map(url => url.pathname).filter(path => path.endsWith('.wasm'));
    assert.deepEqual(modules, [new URL(stem + '.wasm', site).pathname], '首页应只下载一次 WASM');
    const {configs, fonts} = await resources;
    for (const {path, version} of [...configs, ...fonts]) {
        const {origin, pathname} = new URL(path, site);
        const matches = requests.filter(url => url.origin === origin && url.pathname === pathname);
        assert.equal(matches.length, 1, `启动资源应只下载一次 ${path}`);
        if (version) assert.equal(matches[0].searchParams.get('v'), version, path);
    }
    for (const {audio_url} of (await music.json()).tracks) {
        if (!audio_url) continue;
        const audio = new URL(audio_url, site);
        assert(!requests.some(url => url.origin === audio.origin && url.pathname === audio.pathname),
               '首页启动时不应下载音频');
    }
    assert(first.body_url, '首页第一篇文章应有可公开的正文');
    const [body] = await Promise.all([
        responseFor(page, first.body_url), page.mouse.click(563, 760)
    ]);
    assert((await body.json()).blocks.length > 0);
}

async function startup(page) {
    page.setDefaultTimeout(15000);
    const manifest = await (await page.request.get(new URL('startup.json', site).href)).json();
    const fonts = manifest.fonts.map(font => new URL(font.path, site)).filter(url => url.origin === site.origin);
    if (!fonts.length) return open(page);
    const [first, ...others] = fonts;
    const name = decodeURIComponent(first.pathname.split('/').at(-1));
    const matches = url => url.pathname === first.pathname;
    const release = await holdOnce(page, matches, route => route.fulfill({
        status: 200, contentType: 'font/ttf', body: 'invalid font'
    }));
    try {
        await Promise.all([
            page.waitForRequest(request => matches(new URL(request.url()))),
            page.waitForEvent('requestfinished', request => new URL(request.url()).pathname.endsWith('.wasm')),
            ...others.map(font => page.waitForEvent('requestfinished',
                request => new URL(request.url()).pathname === font.pathname)),
            page.goto(site.href, {waitUntil: 'domcontentloaded'})
        ]);
        await page.locator('#qtspinner[data-stage="fonts"]').waitFor();
        await page.locator('#loadingFile').filter({hasText: name}).waitFor();
        assert(await page.locator('.wasm-diagnostics').isHidden());
        assert(await page.locator('.loader-shell').evaluate(el => el.scrollWidth <= el.clientWidth));
        assert.equal(await page.locator('#screen').evaluate(el => getComputedStyle(el).visibility), 'hidden');
        assert.equal(await page.locator('#loadingProgress').getAttribute('role'), 'progressbar');
        await page.waitForFunction(() => {
            const value = Number(document.querySelector('#loadingProgress').getAttribute('aria-valuenow'));
            return value > 0 && value < 100;
        });
    } finally {
        release();
    }
    await page.locator('#qtstatus.is-error').filter({hasText: name}).waitFor();
    assert(await page.locator('.wasm-diagnostics').isVisible());
    await Promise.all([responseFor(page, first.href), page.locator('#retryButton').click()]);
    await page.locator('#screen').waitFor();
    await page.locator('#qtspinner').waitFor({state: 'hidden'});
}

// 在内存中缩小画面并逐行统计像素，按实际渲染状态等待。
async function expectFrame(page, matches, message) {
    const deadline = Date.now() + 10000;
    do {
        const frame = await page.screenshot();
        const rows = await page.evaluate(async encoded => {
            const image = new Image();
            image.src = 'data:image/png;base64,' + encoded;
            await image.decode();
            const ctx = document.createElement('canvas').getContext('2d');
            ctx.drawImage(image, 0, 0, 96, 144);
            const pixels = ctx.getImageData(0, 0, 96, 144).data;
            const bright = Array(144).fill(0), red = Array(144).fill(0);
            for (let i = 0; i < pixels.length; i += 4) {
                const row = Math.floor(i / (96 * 4));
                if (pixels[i] + pixels[i + 1] + pixels[i + 2] > 3 * 128) ++bright[row];
                if (pixels[i] > Math.max(pixels[i + 1], pixels[i + 2]) + 32) ++red[row];
            }
            return {bright, red};
        }, frame.toString('base64'));
        const ratio = counts => (start = 0, end = 144) =>
            counts.slice(start, end).reduce((a, b) => a + b, 0) / (96 * (end - start));
        if (matches(ratio(rows.bright), ratio(rows.red))) return;
    } while (Date.now() < deadline);
    assert.fail(message);
}

function expectTheme(page, dark) {
    // 两类颜色都要存在，避免把空白画布当作主题切换成功。
    return expectFrame(page, light => {
        const ratio = light();
        return dark ? ratio > .01 && ratio < .3 : ratio > .7 && ratio < .99;
    }, `文章未显示${dark ? '深色' : '浅色'}主题或画面为空`);
}

async function gallery(page) {
    const [body] = await Promise.all([
        page.waitForResponse('**/config/articles/*.json*'),
        open(page, '?post=markdown-gallery#controls')
    ]);
    assert((await body.json()).blocks.some(block => block.id === 'controls'));
    await expectTheme(page, true);
    await page.emulateMedia({colorScheme: 'light'});
    await expectTheme(page, false);
}

async function friends(page) {
    // 使用实际站点的一张名片；用户替换示例或清空列表后仍能验证路由。
    const response = await page.request.get(new URL('config/friends.json', site).href);
    const {items} = await response.json();
    const item = items.find(entry => entry.avatar_url && entry.tags.length) ?? items[0];
    const params = new URLSearchParams({friends: '1', page: '0'});
    if (item) params.set('q', item.title);
    if (item?.tags.length) params.set('tag', item.tags[0]);
    await Promise.all([
        item?.avatar_url && responseFor(page, item.avatar_url),
        open(page, '?' + params)
    ]);
    // 页码由 Qt 校正，默认第一页不出现在分享链接中。
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('page'));
    params.delete('page');
    assert.deepEqual(Object.fromEntries(new URL(page.url()).searchParams), Object.fromEntries(params));
}

async function moments(page) {
    const response = await page.request.get(new URL('config/moments.json', site).href);
    const {items} = await response.json();
    const item = items.find(entry => entry.images.length && entry.tags.length) ?? items[0];
    const params = new URLSearchParams({moments: '1', page: '3'});
    const query = item?.location || item?.text.split(' ').slice(0, 3).join(' ');
    if (query) params.set('q', query);
    if (item?.tags.length) params.set('tag', item.tags[0]);
    const thumb = item?.images[0]?.thumbnail;
    // 动态分批追加，分享地址只保存检索条件。图片滚入可视区后才会请求。
    await open(page, '?' + params);
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('page'));
    params.delete('page');
    assert.deepEqual(Object.fromEntries(new URL(page.url()).searchParams), Object.fromEntries(params));
    if (thumb && new URL(thumb, site).origin === site.origin) {
        await page.mouse.move(260, 780);
        await page.mouse.wheel(0, 1250);
        await page.waitForFunction(path => performance.getEntriesByType('resource').some(entry =>
            new URL(entry.name).pathname === path), new URL(thumb, site).pathname);
    }
}

async function momentBatch(page) {
    // 在本机固定首批条数和正文，以下一批的配图请求作为加载成功的标志。
    const preview = 'moment-batch.svg';
    const body = i => ({
        id: 'moment-' + i, published_at: '2026-01-01T00:00:00Z', text: 'Batch ' + i,
        tags: [], blocks: [{type: 'paragraph', spans: [{text: 'Batch ' + i}]}],
        images: i === 1 ? [] : [{url: preview, thumbnail: preview, alt: 'Second', width: 32, height: 32}]
    });
    await page.route('**/config/moments.json*', route => route.fulfill({
        json: {title: '动态', description: 'Moments', page_size: 1, tags: [], items: [body(1), body(2)]}
    }));
    await page.route('**/config/display.json*', async route => {
        const response = await route.fetch();
        await route.fulfill({response, json: {...await response.json(), theme_mode: 'light',
                                               background: 'banner', reduce_motion: false}});
    });
    await page.route('**/' + preview, route => route.fulfill({
        contentType: 'image/svg+xml',
        body: '<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32"><rect width="32" height="32" fill="red"/></svg>'
    }));
    await open(page, '?moments=1&page=7');
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('page'));
    await expectFrame(page, light => light(112, 136) > .88, '动态首批内容未显示');
    const loaded = await page.evaluate(url => performance.getEntriesByName(url).length,
                                       new URL(preview, site).href);
    assert.equal(loaded, 0, '第二批配图不应提前加载');
    await Promise.all([responseFor(page, preview), page.mouse.click(640, 1311)]);
    assert.equal(new URL(page.url()).searchParams.has('page'), false);
    await page.mouse.click(75, 32);
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('moments'));
}

async function anime(page) {
    const response = await page.request.get(new URL('config/anime.json', site).href);
    const {enabled, items} = await response.json();
    if (!enabled) {
        assert.equal(items.length, 0);
        return open(page);
    }
    const item = items.find(entry => entry.cover_url) ?? items[0];
    const params = new URLSearchParams({anime: '1', page: '0'});
    if (item) {
        params.set('q', item.title);
        params.set('status', item.status);
    }
    await open(page, '?' + params);
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('page'));
    params.delete('page');
    assert.deepEqual(Object.fromEntries(new URL(page.url()).searchParams), Object.fromEntries(params));
    if (item?.cover_url) {
        await page.mouse.move(220, 780);
        await page.mouse.wheel(0, 1200);
        await page.waitForFunction(url => performance.getEntriesByName(url).length > 0,
                                   new URL(item.cover_url, site).href);
    }
}

async function compass(page) {
    const response = await page.request.get(new URL('config/compass.json', site).href);
    const {enabled, groups} = await response.json();
    if (!enabled) {
        assert.equal(groups.length, 0);
        return open(page);
    }
    const group = groups.find(group => group.entries.length);
    const params = new URLSearchParams({compass: '1', from: 'share'});
    if (group) {
        params.set('group', group.key);
        params.set('q', group.entries[0].host);
    }
    // 站点罗盘没有分页。清理页码时应保留分组、域名和无关参数。
    await Promise.all([
        responseFor(page, 'config/compass.json'),
        open(page, '?' + params + '&page=3')
    ]);
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('page'));
    assert.deepEqual([...new URL(page.url()).searchParams].sort(), [...params].sort());
}

async function solidBackground(page) {
    await page.route('**/config/display.json*', async route => {
        const response = await route.fetch();
        await route.fulfill({response, json: {...await response.json(), background: 'solid', reduce_motion: true}});
    });
}

async function music(page) {
    const config = await (await page.request.get(new URL('config/music.json', site).href)).json();
    // 仅播放站内实有的音频。固定卡片在左栏首位，避免个人资料高度影响点击位置。
    const tracks = config.tracks.filter(t =>
        t.audio_url && new URL(t.audio_url, site).origin === site.origin).slice(0, 2);
    if (!config.enabled || tracks.length < 2) return open(page);
    const [first, second] = tracks.map(t => new URL(t.audio_url, site).href);
    await solidBackground(page);
    await page.route('**/config/sidebar.json*', route => route.fulfill({
        json: {left: ['music'], sticky: ['tags'], right: ['stats']}
    }));
    await page.route('**/config/music.json*', route => route.fulfill({
        json: {...config, tracks, default_track_id: tracks[0].id, default_mode: 'sequence', default_volume: .6}
    }));
    const requests = [];
    page.on('request', request => {
        if ([first, second].includes(request.url())) requests.push(request.url());
    });
    const cover = tracks[0].cover_url && new URL(tracks[0].cover_url, site);
    const ready = cover?.origin === site.origin ? responseFor(page, cover.href) : null;
    await open(page, '?projects=1&page=2');
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('page'));
    // 地址规范化时侧栏尚未完成首帧布局，等待封面和 Qt 的下一轮绘制。
    await ready;
    const painted = () => page.evaluate(() => new Promise(resolve =>
        requestAnimationFrame(() => requestAnimationFrame(resolve))));
    await painted();
    assert.equal(requests.length, 0, '点击播放前不应请求音频');

    const toggle = () => page.mouse.click(157, 271);
    await toggle();
    const player = await page.waitForSelector('audio#sidebarMusic', {state: 'attached'});
    const playing = url => page.waitForFunction(([audio, src]) =>
        audio.currentSrc === src && !audio.paused && audio.currentTime > .1 && Number.isFinite(audio.duration),
        [player, url]);
    await playing(first);
    await toggle();
    await page.waitForFunction(audio => audio.paused, player);
    await page.mouse.click(157, 220);
    await page.waitForFunction(audio =>
        !audio.seeking && Math.abs(audio.currentTime / audio.duration - .5) < .1, player);
    assert(await player.evaluate(audio => audio.paused), '暂停拖动后不应自动播放');
    const volume = await player.evaluate(audio => audio.volume);
    assert(volume > 0);
    await page.mouse.click(215, 189);
    await page.waitForFunction(audio => audio.muted || audio.volume === 0, player);
    await page.mouse.click(215, 189);
    await page.waitForFunction(([audio, volume]) => !audio.muted && audio.volume === volume, [player, volume]);
    await toggle();
    await playing(first);
    await page.mouse.click(215, 271);
    await playing(second);
    // 让浏览器实际播放到结尾，验证三种模式。随机模式下仅有另一首可选。
    const finish = () => player.evaluate(audio => { audio.currentTime = Math.max(0, audio.duration - .25); });
    await finish();
    await playing(first);
    await page.mouse.click(261, 271);
    await painted();
    await page.mouse.click(126, 382);
    await playing(second);
    await page.mouse.click(54, 271);
    await finish();
    await page.waitForFunction(audio => !audio.paused && audio.currentTime > .1 && audio.currentTime < 2, player);
    assert.equal(await player.evaluate(audio => audio.currentSrc), second);
    await page.mouse.click(54, 271);
    await finish();
    await playing(first);
    assert.equal(await page.locator('audio').count(), 1, '切歌后应只保留一个播放器');
}

async function morePages(page) {
    const menu = await (await page.request.get(new URL('config/top_bar.json', site).href)).json();
    const keys = ['timeline', 'projects', 'devices', 'games', 'skills', 'about'];
    // 以下点击坐标对应示例的桌面导航。自定义站点可自由增删栏目。
    if (!keys.every((key, i) => menu.links[7]?.children?.[i]?.url === '/' + key + '/')) return open(page);
    await solidBackground(page);
    await open(page, '?projects=1&category=theme&q=Shirone&from=menu&page=2');
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('page'));
    assert.deepEqual(Object.fromEntries(new URL(page.url()).searchParams),
                     {projects: '1', category: 'theme', q: 'Shirone', from: 'menu'});
    for (const [i, key] of keys.entries()) {
        if (i === 0) await page.mouse.move(960, 33);
        else await page.mouse.click(960, 33);
        // 点击菜单行靠右一侧，覆盖以前被滚动条裁掉的区域。
        await page.mouse.click(1080, 86 + i * 44);
        await page.waitForFunction(name => new URL(location.href).searchParams.has(name), key);
        assert.deepEqual(Object.fromEntries(new URL(page.url()).searchParams), {[key]: '1', from: 'menu'});
        await page.mouse.move(705, 98);
    }
}

async function albums(page) {
    const {enabled, items} = await (await page.request.get(new URL('config/albums.json', site).href)).json();
    if (!enabled) {
        assert.equal(items.length, 0);
        return open(page);
    }
    // 自定义站点可以替换或删除示例。存在示例时走完整的移动端详情与返回流程。
    const album = items.find(item => item.id === 'AcgExample' && !item.protected);
    if (!album) return open(page, '?albums=1');
    const params = new URLSearchParams({albums: '1', q: album.title, from: 'share'});
    if (album.tags.length) params.set('tag', album.tags[0]);
    const requests = [];
    page.on('request', request => requests.push(request.url()));
    const [response] = await Promise.all([
        responseFor(page, 'config/albums/' + album.id + '.json'),
        open(page, '?' + params + '&album=' + album.id)
    ]);
    const {photos} = await response.json();
    assert.equal(photos.length, album.photo_count);
    // 固定点击坐标只适用于原示例的标题、标签行数和 22 张本地照片的版式。
    if (album.title !== 'Some lovely pictures' || photos.length !== 22) return;
    const originals = new Set(photos.map(photo => new URL(photo.url, site).href));
    const thumbs = new Set(photos.map(photo => new URL(photo.thumbnail, site).href));
    const opened = () => requests.filter(url => originals.has(url));
    await page.waitForFunction(urls => performance.getEntriesByType('resource').some(entry =>
        urls.includes(entry.name)), [...thumbs]);
    assert.equal(opened().length, 0, '进入相册不应下载原图');
    assert(requests.filter(url => thumbs.has(url)).length < photos.length, '首屏不应下载整本相册');
    const nextImage = () => page.waitForResponse(r => originals.has(r.url()) && r.ok());
    // 多线程下收到响应时原图可能仍在解码，立即重开会复用在途任务。
    // 等示例图出现在中央，且下方标题区已经被灯箱遮暗，再验证释放后的请求。
    const firstPhoto = () => expectFrame(page, light => light(38, 100) > .2 && light(120, 128) < .05,
                                        '未显示相册第一张原图');
    await Promise.all([nextImage(), page.mouse.click(110, 802)]);
    await firstPhoto();
    assert.equal(opened().length, 1, '灯箱预览条不应额外下载原图');
    await Promise.all([nextImage(), page.keyboard.press('ArrowRight')]);
    assert.equal(new Set(opened()).size, 2);
    await page.keyboard.press('Escape');
    // 路由拦截会禁用浏览器 HTTP 缓存。关掉灯箱后再次查看，Qt 应重新索取第一张原图。
    await Promise.all([responseFor(page, opened()[0]), page.mouse.click(110, 802)]);
    await firstPhoto();
    assert.equal(opened().length, 3, '原图只在查看期间持有，重开时不应请求相邻原图');
    await page.keyboard.press('Escape');
    await page.mouse.click(59, 613);
    await page.waitForFunction(() => !new URL(location.href).searchParams.has('album'));
    assert.deepEqual([...new URL(page.url()).searchParams].sort(), [...params].sort());
}

async function videoPoster(page) {
    const clip = new URL('Images/Posts/markdown-gallery/countdown.mp4', site).href;
    const videos = [];
    page.on('request', request => {
        if (request.url() === clip) videos.push(request);
    });
    await page.route('**/config/display.json*', async route => {
        const response = await route.fetch();
        await route.fulfill({response, json: {...await response.json(), theme_mode: 'dark',
                                               background: 'solid', texture_opacity: 0, reduce_motion: true}});
    });
    const [cover] = await Promise.all([
        page.waitForResponse('**/Images/video-posters/*.webp'),
        open(page, '?post=markdown-gallery#' + encodeURIComponent('本地短片--六秒倒计时'))
    ]);
    assert(cover.ok());
    // 倒计时示例是红色片头。播放时下方画面会让出空间给深色控制条。
    const preview = () => expectFrame(page, (_, red) => red(32, 50) > .5 && red(55, 59) > .5,
                                     '视频封面未显示');
    await preview();
    assert.equal(videos.length, 0, '显示封面时不应请求原视频');
    await Promise.all([responseFor(page, clip), page.mouse.click(195, 216)]);
    await expectFrame(page, (_, red) => red(55, 59) < .1, '未显示播放控制条');
    await page.keyboard.press('Escape');
    await preview();
}

async function video(page) {
    // 使用示例文章的版式。第一张卡片改为手动打开，第二张模拟旧文章中带自动播放参数的地址。
    await page.route(new URL('config/articles/*.json*', site).href, async route => {
        const response = await route.fetch();
        const article = await response.json();
        article.blocks.find(b => b.provider === 'youtube').preload = 'none';
        article.blocks.find(b => b.provider === 'bilibili').src += '&autoplay=1';
        await route.fulfill({json: article});
    });
    const requests = [];
    for (const host of ['www.youtube-nocookie.com', 'player.bilibili.com', 'www.acfun.cn']) {
        await page.route(`https://${host}/**`, route => {
            requests.push(new URL(route.request().url()));
            return route.fulfill({contentType: 'text/html', body:
                '<button onclick="document.documentElement.requestFullscreen()">全屏</button>'});
        });
    }

    const players = page.locator('body > iframe');
    const loaded = host => page.waitForEvent('framenavigated', f => f.url().startsWith(`https://${host}/`));
    await Promise.all([loaded('player.bilibili.com'), open(page, '?post=video')]);
    assert.equal(requests.length, 1);
    assert.equal(requests[0].searchParams.get('autoplay'), '0');
    assert(await players.evaluate(frame => frame.offsetTop >= innerHeight));
    assert.equal(await players.isVisible(), false);

    const [player] = await Promise.all([loaded('www.youtube-nocookie.com'), page.mouse.click(300, 800)]);
    assert.equal(requests[1].searchParams.get('autoplay'), '1');
    assert.equal(await players.count(), 1);

    // 从跨源播放器内部进入全屏。外层 iframe 即使尺寸正确，仍可能被文章卡片的遮罩裁掉。
    await players.waitFor({state: 'visible'});
    const embedded = await players.boundingBox();
    const mask = await players.evaluate(frame => getComputedStyle(frame).clipPath);
    assert.match(mask, /^polygon\(/);
    const waitForSize = size => player.waitForFunction(({width, height}) =>
        innerWidth === width && innerHeight === height, size);
    await player.getByRole('button').click();
    await page.waitForFunction(() => document.fullscreenElement);
    assert(await players.evaluate(frame => {
        const style = getComputedStyle(frame);
        return document.fullscreenElement === frame && style.clipPath === 'none' && style.visibility === 'visible';
    }), '全屏播放器仍受文章卡片裁剪或遮挡');
    await waitForSize(page.viewportSize());
    await player.evaluate(() => document.exitFullscreen());
    await waitForSize(embedded);
    await players.hover();
    assert.deepEqual(await players.boundingBox(), embedded);
    assert.equal(await players.evaluate(frame => getComputedStyle(frame).clipPath), mask);

    // 鼠标留在播放器上滚动。远处的卡片进入预加载区，当前播放器保留且没有重新加载。
    await Promise.all([loaded('www.acfun.cn'), page.mouse.wheel(0, 950)]);
    assert.equal(requests.length, 3);
    assert.equal(await players.count(), 2);
    assert.equal(requests.filter(url => url.hostname === 'www.youtube-nocookie.com').length, 1);

    await page.mouse.click(95, 31);
    await players.first().waitFor({state: 'detached'});
}

try {
    if (software) {
        const probe = await browser.newPage();
        const renderer = await probe.evaluate(() => {
            const gl = document.createElement('canvas').getContext('webgl2');
            const info = gl?.getExtension('WEBGL_debug_renderer_info');
            return info ? gl.getParameter(info.UNMASKED_RENDERER_WEBGL) : '';
        });
        await probe.close();
        assert.match(renderer, /SwiftShader/i, '未启用软件渲染，已取消浏览器测试');
        console.log('WebGL 使用 SwiftShader 软件渲染');
    }
    await scenario('首页打开文章', 1440, 1024, home);
    await scenario('启动时显示下载进度、字体失败提示和重试', 390, 844, startup);
    await scenario('移动端 MDX 和系统主题切换', 390, 844, gallery, 'dark');
    await scenario('友链筛选直达、头像和分享链接', 1280, 900, friends);
    await scenario('动态筛选直达、配图和分享链接', 1280, 960, moments);
    await scenario('动态加载更多、配图和返回首页', 1280, 1440, momentBatch);
    await scenario('番剧状态、搜索直达和本地封面', 1440, 1050, anime);
    await scenario('站点罗盘分组、域名搜索和分享链接', 390, 844, compass);
    await scenario('音乐卡片播放、暂停、跳转、静音、点歌及三种播放模式', 1320, 1040, music);
    await scenario('更多菜单六页切换与分类分享地址', 1320, 1040, morePages);
    await scenario('相册直达、缩略图、原图翻页和返回筛选结果', 390, 844, albums);
    await scenario('本地视频封面、点击播放和关闭后恢复', 390, 720, videoPoster, 'dark');
    await scenario('平台视频预加载、点击、全屏、滚动和离页', 640, 1000, video);
} finally {
    await browser.close();
}
