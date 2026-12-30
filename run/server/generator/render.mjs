// 在隔离的本地页面加载随 npm 安装的字体和排版引擎，禁止访问外部资源。
import { chromium } from "playwright-core";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

const modules = fileURLToPath(new URL("../node_modules/", import.meta.url));
const fonts = fileURLToPath(new URL("../www/font/Shirone/", import.meta.url));
const tasks = JSON.parse(readFileSync(0, "utf8"));
const browser = await chromium.launch({
    channel: process.env.SHIRONE_BROWSER || (process.platform === "win32" ? "msedge" : "chrome"),
    chromiumSandbox: true
});
try {
    const page = await browser.newPage({deviceScaleFactor: 2, viewport: {width: 1600, height: 1200}});
    await page.route("**/*", route => {
        const name = new URL(route.request().url()).pathname;
        if (/^\/fonts\/KaTeX_[\w-]+\.woff2$/.test(name))
            return route.fulfill({path: modules + "katex/dist" + name, contentType: "font/woff2"});
        if (/^\/(Outfit-(400|500|700)|Yozai-Medium)\.ttf$/.test(name))
            return route.fulfill({path: fonts + name.slice(1), contentType: "font/ttf"});
        if (name === "/") return route.fulfill({contentType: "text/html", body:
            '<!doctype html><style>body{margin:0}main{display:inline-block;padding:3px}svg{display:block}.katex-display{margin:0!important}</style><main></main>'});
        return route.abort();
    });
    await page.goto("https://render.invalid/");
    await page.addStyleTag({path: modules + "katex/dist/katex.min.css"});
    await page.addScriptTag({path: modules + "katex/dist/katex.min.js"});
    if (tasks.some(task => task.kind === "diagram")) {
        await page.addScriptTag({path: modules + "mermaid/dist/mermaid.min.js"});
        await page.addScriptTag({path: fileURLToPath(new URL("diagram.js", import.meta.url))});
        // 时序图在 body 下临时建 SVG 测量消息，通用 sans-serif 的度量会因操作系统而异。
        // 限定到测量节点，按参考页的行高和字距为消息留白，实际文字仍用图表字号。
        await page.addStyleTag({content: [400, 500, 700].map(weight =>
            `@font-face{font-family:Outfit;font-weight:${weight};src:url(/Outfit-${weight}.ttf)}`).join("") + `
            @font-face{font-family:Yozai;src:url(/Yozai-Medium.ttf)}
            body{font-family:Outfit,Yozai,sans-serif}
            body.sequence > svg text {
                font-family:Outfit,Yozai,sans-serif !important;
                font-size:1.1rem !important;
                letter-spacing:-.3px;
            }`});
        await page.evaluate(() => Promise.all([400,500,700].map(weight => document.fonts.load(weight + " 16px Outfit"))
            .concat(document.fonts.load("16px Yozai"))));
    }
    for (const task of tasks) {
        try {
            const diagram = await page.evaluate(async ({kind, source}) => {
                const root = document.querySelector("main");
                root.replaceChildren();
                root.style.color = "";
                if (kind === "diagram") return renderDiagram(root, source);
                katex.render(source, root, {displayMode: kind === "display", trust: false});
                await document.fonts.ready;
            }, task);
            if (diagram) {
                console.log(JSON.stringify(diagram));
                continue;
            }
            const root = page.locator("main");
            const snapshot = async () => (await root.screenshot({omitBackground: true, animations: "disabled"})).toString("base64");
            const result = {mask: await snapshot()};
            // 两次采样只改变继承色，显式颜色和背景不变。普通公式仍只保存一张图。
            if (await root.locator('[style*="color"]').count()) {
                await root.evaluate(element => element.style.color = "white");
                result.whiteInk = await snapshot();
            }
            console.log(JSON.stringify(result));
        } catch (error) {
            console.log(JSON.stringify({error: error.message}));
        }
    }
} finally {
    await browser.close();
}
