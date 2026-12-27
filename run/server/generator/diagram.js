// 仅在生成时运行。用互异的占位色传递语义，Qt 按当前调色板替换，布局不依赖主题。
const roles = {
    canvas: "background edgeLabelBackground labelBackground labelBackgroundColor altBackground relationLabelBackground attributeBackgroundColorOdd commitLabelBackground pieStrokeColor altSectionBkgColor",
    text: "textColor titleColor labelTextColor signalTextColor loopTextColor transitionLabelColor innerEndBackground classText relationLabelColor branchLabelColor commitLabelColor pieTitleTextColor pieLegendTextColor taskTextLightColor taskTextDarkColor taskTextOutsideColor",
    line: "lineColor arrowheadColor defaultLinkColor clusterBorder actorLineColor signalColor labelBoxBorderColor transitionColor compositeBorder relationColor gridColor doneTaskBorderColor",
    node: "mainBkg primaryColor nodeBkg actorBkg stateBkg tagLabelBackground taskBkgColor",
    nodeText: "primaryTextColor nodeTextColor actorTextColor stateLabelColor tagLabelColor taskTextColor",
    nodeBorder: "primaryBorderColor nodeBorder actorBorder tagLabelBorder taskBorderColor activeTaskBorderColor",
    secondary: "secondaryColor activationBkgColor",
    secondaryText: "secondaryTextColor",
    secondaryBorder: "secondaryBorderColor activationBorderColor",
    note: "tertiaryColor noteBkgColor",
    noteText: "tertiaryTextColor noteTextColor",
    noteBorder: "tertiaryBorderColor noteBorderColor",
    primary: "specialStateColor activeTaskBkgColor",
    onPrimary: "sequenceNumberColor",
    low: "clusterBkg compositeBackground attributeBackgroundColorEven sectionBkgColor",
    container: "labelBoxBkgColor compositeTitleBackground sectionBkgColor2",
    high: "doneTaskBkgColor",
    error: "todayLineColor critBorderColor",
    errorContainer: "critBkgColor",
    lowText: "", containerText: "", highText: ""
};
// Mermaid 会根据主色动态推导饼图和分支色，把推导留给 Qt 的当前主题。
for (let i = 4; i <= 12; i++) roles["pie" + i] = "pie" + i;
for (let i = 0; i < 8; i++) roles["git" + i] = "git" + i;
const colors = {};
const variables = { fontFamily: "Outfit, Yozai, sans-serif" };
const tokens = new Map();
for (const [index, [role, keys]] of Object.entries(roles).entries()) {
    const color = "#7124" + (32 + index).toString(16);
    colors[role] = color;
    tokens.set("rgb(113, 36, " + (32 + index) + ")", "@" + role + "@");
    for (const key of keys.split(" ").filter(Boolean)) variables[key] = color;
}
for (let i = 0; i < 8; i++) variables["gitBranchLabel" + i] = colors.text;

// 对应参考项目 mermaid.css 中优先于 Mermaid 默认样式的规则。
function applyTheme(svg) {
    function paint(selector, fill, stroke) {
        for (const item of svg.querySelectorAll(selector)) {
            if (fill) {
                item.style.setProperty("fill", colors[fill], "important");
                item.style.setProperty("color", colors[fill], "important");
            }
            if (stroke) item.style.setProperty("stroke", colors[stroke], "important");
        }
    }
    paint(".flowchart-link,.edgePath path,.messageLine0,.messageLine1,.actor-line,.loopLine,.relation,.transition,.axis path,.axis line,.tick line,.grid line", null, "line");
    paint(".arrowheadPath", "line");
    const kind = svg.getAttribute("aria-roledescription");
    if (svg.classList.contains("mindmapDiagram")) {
        paint(".edgePaths path,.edge,[class*='section-edge'],.node-line-", null, "line");
        paint(".mindmap-node > :is(.node-bkg,.label-container,circle,path,rect,polygon)", "high", "line");
        paint(".mindmap-node .nodeLabel", "text");
    } else if (kind === "journey") {
        paint("rect.journey-section,.journey-section > rect", "low");
        paint(".journey-section :is(text,.label,span),div.journey-section", "lowText");
        paint("rect.task,.task > rect", "container");
        paint(".task :is(text,.label,span),div.task", "containerText");
        paint("marker path", "line", "line");
    } else if (kind === "timeline") {
        paint(".timeline-node .node-bkg", "high", "line");
        paint(".timeline-node :is(text,.nodeLabel,span),:scope > text", "highText");
        paint(".timeline-node [class^=node-line],.lineWrapper line", null, "line");
        paint("marker path", "line", "line");
    } else if (kind === "gitGraph") {
        paint(".branchLabelBkg,.commit-label-bkg", "container", "line");
        paint(".branchLabel :is(text,tspan),.commit-label", "containerText");
    } else if (kind === "kanban") {
        paint(".cluster > rect", "low", "line");
        paint(".cluster-label,.cluster-label :is(.nodeLabel,p)", "lowText");
        paint(".node :is(rect,polygon,path)", "container", "line");
        paint(".node :is(.nodeLabel,foreignObject,span,p)", "containerText");
    } else if (kind === "classDiagram") {
        paint(".node .label-container :is(path,rect)", "node", "line");
        paint(".node :is(.label-group,.members-group,.methods-group,.nodeLabel,foreignObject,span,p),.edgeLabel .labelBkg,.labelBkg :is(.edgeLabel,p)", "nodeText");
        for (const label of svg.querySelectorAll(".edgeLabel .labelBkg")) label.style.background = colors.node;
    } else {
        if (kind === "er") {
            paint(".row-rect-odd path:not([fill=none])", "canvas");
            paint(".row-rect-even path:not([fill=none])", "low");
        }
        paint("text,.label,.nodeLabel", "text");
        paint(".node :is(.label,.nodeLabel,foreignObject,span,p)", "nodeText");
        paint(".edgeLabel :is(p,span,text)", "text");
        if (kind === "er") paint(".node [class*=attribute-] :is(foreignObject,span,p)", "text");
    }
}

// QtSvg 不执行 HTML 和浏览器级联规则。把换行后的标签和计算样式固化为基本 SVG 元素。
function exportSvg(svg) {
    const ns = svg.namespaceURI;
    const element = (tag, attrs) => {
        const item = document.createElementNS(ns, tag);
        for (const [key, value] of Object.entries(attrs)) item.setAttribute(key, value);
        return item;
    };
    const color = value => tokens.get(value) ?? value.replace(/url\("[^"#]*#([^"]+)"\)/, "url(#$1)");
    function label(text, x, y, style, fill) {
        const item = element("text", {x, y, fill: color(fill), "font-size": parseFloat(style.fontSize),
            "font-family": Number(style.fontWeight) === 500 ? "Outfit Medium" : "Outfit",
            "font-weight": style.fontWeight, "font-style": style.fontStyle});
        item.textContent = text;
        return item;
    }
    function html(source) {
        const group = element("g", {});
        const inverse = source.getScreenCTM().inverse();
        const nodes = document.createTreeWalker(source, NodeFilter.SHOW_TEXT);
        const range = document.createRange();
        for (let node = nodes.nextNode(); node; node = nodes.nextNode()) {
            const style = getComputedStyle(node.parentElement);
            // 浏览器已完成断行。按实际行框逐行取字，保留 <br> 和自动折行。
            let line, text;
            function flush() {
                if (!text) return;
                const pos = new DOMPoint(line.left, line.top + line.height / 2).matrixTransform(inverse);
                const baseline = pos.y + parseFloat(style.fontSize) * 0.35;
                if (style.backgroundColor !== "rgba(0, 0, 0, 0)")
                    group.append(element("rect", {x:pos.x, y:pos.y-line.height/2, width:line.width, height:line.height, fill: color(style.backgroundColor)}));
                group.append(label(text, pos.x, baseline, style, style.color));
            }
            for (let i = 0; i < node.length; i++) {
                range.setStart(node, i);
                range.setEnd(node, i+1);
                const box = range.getBoundingClientRect();
                if (!box.height) continue;
                if (!line || box.top !== line.top) {
                    flush();
                    line = box;
                    text = "";
                }
                line.width = box.right - line.left;
                text += node.data[i];
            }
            flush();
        }
        return group;
    }
    const geometry = "id transform x y x1 y1 x2 y2 width height d points cx cy rx ry r markerWidth markerHeight markerUnits orient refX refY viewBox preserveAspectRatio offset gradientUnits gradientTransform".split(" ");
    const defaults = {opacity:"1", "fill-opacity":"1", "stroke-opacity":"1", "stroke-width":"1px",
        "stroke-dasharray":"none", "stroke-dashoffset":"0px", "stroke-linecap":"butt", "stroke-linejoin":"miter",
        "fill-rule":"nonzero", "marker-start":"none", "marker-end":"none"};
    function convert(source) {
        const style = getComputedStyle(source);
        const tag = source.localName;
        if (style.display === "none" || style.visibility === "hidden") return;
        if (tag === "rect" && !source.width.baseVal.value) return;
        if (tag === "switch") return convert(source.firstElementChild);
        if (tag === "text") {
            const group = element("g", {});
            if (source.hasAttribute("transform")) group.setAttribute("transform", source.getAttribute("transform"));
            const nodes = document.createTreeWalker(source, NodeFilter.SHOW_TEXT);
            let index = 0;
            for (let node = nodes.nextNode(); node; node = nodes.nextNode()) {
                const text = node.data.replace(/\s+/g, " ").trim();
                if (!text || index >= source.getNumberOfChars()) continue;
                const pos = source.getStartPositionOfChar(index);
                const font = getComputedStyle(node.parentElement);
                // getStartPositionOfChar 返回当前对齐基线，QtSvg 的 text 使用字母基线。
                const dy = {central: 0.375, middle: 0.24, hanging: 0.8}[font.dominantBaseline] ?? 0;
                group.append(label(text, pos.x, pos.y + parseFloat(font.fontSize) * dy, font, font.fill));
                index += text.length;
            }
            return group;
        }
        if (!/^(svg|g|a|defs|marker|rect|circle|ellipse|line|path|polygon|polyline|linearGradient|radialGradient|stop|foreignObject)$/.test(tag)) return;
        const item = tag === "foreignObject" ? html(source) : element(tag === "a" ? "g" : tag, {});
        for (const key of geometry)
            if (source.hasAttribute(key)) item.setAttribute(key, source.getAttribute(key));
        if (tag === "stop") {
            item.setAttribute("stop-color", color(style.stopColor));
            item.setAttribute("stop-opacity", style.stopOpacity);
        }
        if (source instanceof SVGGeometryElement) {
            item.setAttribute("fill", color(style.fill));
            if (style.stroke !== "none") item.setAttribute("stroke", color(style.stroke));
            for (const [key, fallback] of Object.entries(defaults)) {
                const value = style.getPropertyValue(key);
                if (value && value !== fallback) item.setAttribute(key, color(value).replaceAll("px", ""));
            }
        }
        if (tag !== "foreignObject") {
            for (const child of source.children) {
                const result = convert(child);
                if (result) item.append(result);
            }
        }
        return item;
    }
    const result = convert(svg);
    result.removeAttribute("width");
    result.removeAttribute("height");
    return new XMLSerializer().serializeToString(result);
}

async function renderDiagram(root, source) {
    document.body.classList.toggle("sequence", /^\s*sequenceDiagram\b/m.test(source));
    mermaid.initialize({startOnLoad: false, securityLevel: "strict", suppressErrorRendering: true,
        layout: "dagre", look: "classic", theme: "base", themeVariables: variables,
        handDrawnSeed: 1, deterministicIds: true, deterministicIDSeed: "shirone"});
    const {svg} = await mermaid.render("diagram", source);
    root.innerHTML = svg;
    const graphic = root.querySelector("svg");
    const {width, height} = graphic.viewBox.baseVal;
    if (!(width > 0 && height > 0)) throw new Error("无效的 Mermaid 视口");
    graphic.style.cssText = "display:block;max-width:none;width:" + width + "px;height:" + height + "px";
    graphic.setAttribute("text-rendering", "geometricPrecision");
    applyTheme(graphic);
    await document.fonts.ready;
    return {width, height, title: graphic.querySelector("title")?.textContent.trim(), svg: exportSvg(graphic)};
}
