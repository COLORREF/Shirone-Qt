import { readFileSync } from "node:fs";
import { ExpressiveCode, isInlineStyleAnnotation, loadShikiTheme } from "expressive-code";
import { pluginCollapsibleSections, pluginCollapsibleSectionsData } from "@expressive-code/plugin-collapsible-sections";
import { pluginLineNumbers } from "@expressive-code/plugin-line-numbers";

// 与 Shirone 的 expressiveCodeShared 一致。保留动态背景声明，供引擎按主题计算标记上的文字对比度。
const engine = new ExpressiveCode({
    themes: await Promise.all(["github-light", "github-dark"].map(name => loadShikiTheme(name))),
    plugins: [pluginCollapsibleSections(), pluginLineNumbers()],
    defaultProps: {wrap: true, overridesByLang: {shellsession: {showLineNumbers: false}}},
    styleOverrides: {
        codeBackground: "var(--codeblock-bg)",
        textMarkers: {delHue: 0, insHue: 180, markHue: 250}
    },
    frames: {showCopyToClipboardButton: false}
});

// Qt 的八位颜色是 AARRGGBB，CSS 的透明度在最后。
function qtColor(color) {
    return color.length === 9 ? "#" + color.slice(7) + color.slice(1, 7) : color;
}

function serializeLine(line) {
    const result = {spans: []};
    const annotations = line.getAnnotations();
    // 深浅主题的分词边界、行内标记和对比度修正区间可能不同。按所有边界切分，后加的修正覆盖原色。
    const boundaries = new Set([0, line.text.length]);
    for (const {inlineRange, markerType, label} of annotations) {
        if (inlineRange) {
            boundaries.add(inlineRange.columnStart);
            boundaries.add(inlineRange.columnEnd);
        } else if (markerType) {
            result.mark = markerType;
            result.label = label;
        }
    }
    const offsets = [...boundaries].sort((a, b) => a - b);
    const indices = new Map(offsets.map((pos, i) => [pos, i]));
    const styles = offsets.slice(1).map(() => ({}));
    for (const annotation of annotations) {
        const {inlineRange, markerType, styleVariantIndex: theme} = annotation;
        if (!inlineRange) continue;
        for (let i = indices.get(inlineRange.columnStart); i < indices.get(inlineRange.columnEnd); ++i) {
            const style = styles[i];
            if (markerType) style.mark = markerType;
            if (!isInlineStyleAnnotation(annotation)) continue;
            if (annotation.color) (style.fg ??= [])[theme] = qtColor(annotation.color);
            if (annotation.bgColor) (style.bg ??= [])[theme] = qtColor(annotation.bgColor);
            for (const flag of ["bold", "italic", "underline", "strikethrough"])
                if (annotation[flag]) style[flag] = true;
        }
    }
    let previous;
    for (const [i, style] of styles.entries()) {
        const text = line.text.slice(offsets[i], offsets[i + 1]);
        const key = JSON.stringify(style);
        if (key === previous) result.spans.at(-1).text += text;
        else result.spans.push({text, ...style});
        previous = key;
    }
    return result;
}

async function highlight({code, language, meta}) {
    const {renderedGroupContents} = await engine.render({code, language: language || "text", meta});
    const [{codeBlock, renderedBlockAst}] = renderedGroupContents;
    const {props} = codeBlock;
    const {sections} = pluginCollapsibleSectionsData.getOrCreateFor(codeBlock);
    const terminal = renderedBlockAst.properties.className.includes("is-terminal");
    return {
        type: "code", language: language ? codeBlock.language : "",
        title: props.frame === "none" ? "" : props.title ?? "",
        frame: terminal ? "terminal" : props.frame ?? "code",
        wrap: props.wrap, preserveIndent: props.preserveIndent ?? true,
        numbers: props.showLineNumbers ?? true, start: props.startLineNumber ?? 1,
        collapse: sections.map(({from, to}) => [from, to]),
        lines: codeBlock.getLines().map(serializeLine)
    };
}

const results = [];
for (const block of JSON.parse(readFileSync(0, "utf8"))) {
    try {
        results.push(await highlight(block));
    } catch {
        // 单个围栏参数出错时，其他代码继续高亮。原文由生成器保留。
        results.push({error: true});
    }
}
process.stdout.write(JSON.stringify(results));
