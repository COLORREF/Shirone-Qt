// 在隔离的本地页面加载随 npm 安装的字体和排版引擎，禁止访问外部资源。
import { chromium } from "playwright-core";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

const modules = fileURLToPath(new URL("../node_modules/", import.meta.url));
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
        if (name === "/") return route.fulfill({contentType: "text/html", body:
            '<!doctype html><style>body{margin:0}main{display:inline-block;padding:3px}svg{display:block}.katex-display{margin:0!important}</style><main></main>'});
        return route.abort();
    });
    await page.goto("https://render.invalid/");
    await page.addStyleTag({path: modules + "katex/dist/katex.min.css"});
    await page.addScriptTag({path: modules + "katex/dist/katex.min.js"});
    await page.addScriptTag({path: modules + "mermaid/dist/mermaid.min.js"});
    for (const task of tasks) {
        try {
            await page.evaluate(async ({kind, source}) => {
                const root = document.querySelector("main");
                root.replaceChildren();
                if (kind === "inline" || kind === "display") {
                    katex.render(source, root, {displayMode: kind === "display", trust: false});
                } else {
                    mermaid.initialize({startOnLoad: false, securityLevel: "strict", theme: kind,
                        deterministicIds: true, deterministicIDSeed: "shirone"});
                    const {svg} = await mermaid.render("diagram", source);
                    root.innerHTML = svg;
                    const graphic = root.querySelector("svg");
                    const box = graphic.viewBox.baseVal;
                    const scale = Math.min(1, 1500 / box.width, 3000 / box.height);
                    graphic.style.maxWidth = "none";
                    graphic.style.width = Math.ceil(box.width * scale) + "px";
                    graphic.style.height = Math.ceil(box.height * scale) + "px";
                }
                await document.fonts.ready;
            }, task);
            const png = await page.locator("main").screenshot({omitBackground: true, animations: "disabled"});
            console.log(JSON.stringify({png: png.toString("base64")}));
        } catch (error) {
            console.log(JSON.stringify({error: error.message}));
        }
    }
} finally {
    await browser.close();
}
