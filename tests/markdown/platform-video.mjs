// 运行本地预览服务后执行 node tests/markdown/platform-video.mjs [站点地址]
import {strict as assert} from 'node:assert';
import {createRequire} from 'node:module';

const require = createRequire(new URL('../../run/server/package.json', import.meta.url));
const {chromium} = require('playwright-core');
const site = process.argv[2] ?? 'http://127.0.0.1:8000/';
const channel = process.env.SHIRONE_BROWSER || (process.platform === 'win32' ? 'msedge' : 'chrome');
const browser = await chromium.launch({channel, chromiumSandbox: true});
try {
    const page = await browser.newPage({viewport: {width: 640, height: 1000}, deviceScaleFactor: 1});
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));

    // 使用示例文章的版式。第一张卡片改为手动打开，第二张模拟旧文章中带自动播放参数的地址。
    await page.route('**/config/articles/*.json*', async route => {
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
            return route.fulfill({contentType: 'text/html', body: '<body>Player</body>'});
        });
    }

    const players = page.locator('body > iframe');
    const loaded = host => page.waitForEvent('framenavigated', f => f.url().startsWith(`https://${host}/`));
    const preview = loaded('player.bilibili.com');
    await page.goto(new URL('?post=video', site).href, {waitUntil: 'domcontentloaded'});
    await preview;
    assert.equal(requests.length, 1);
    assert.equal(requests[0].searchParams.get('autoplay'), '0');
    const top = await players.evaluate(frame => frame.offsetTop);
    assert(top > 1000 && top < 1240);
    assert.equal(await players.isVisible(), false);

    const manual = loaded('www.youtube-nocookie.com');
    await page.mouse.click(300, 800);
    await manual;
    assert.equal(requests[1].searchParams.get('autoplay'), '1');
    assert.equal(await players.count(), 1);

    // 鼠标留在播放器上滚动。远处的卡片进入预加载区，当前播放器保留且没有重新加载。
    const next = loaded('www.acfun.cn');
    await page.mouse.wheel(0, 950);
    await next;
    assert.equal(requests.length, 3);
    assert.equal(await players.count(), 2);
    assert.equal(requests.filter(url => url.hostname === 'www.youtube-nocookie.com').length, 1);

    await page.mouse.click(95, 31);
    await players.first().waitFor({state: 'detached'});
    assert.deepEqual(errors, []);
    console.log('平台视频预加载、点击、滚动与离开文章检查通过');
} finally {
    await browser.close();
}
