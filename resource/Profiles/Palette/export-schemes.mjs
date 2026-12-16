// Node 24，参考仓库安装锁定的依赖后执行。客户端仅读取 RGB 表和索引。
import {registerHooks} from 'node:module';
import {writeFileSync} from 'node:fs';

// material-color-utilities 0.4.0 中部分相对导入省略了 .js。
registerHooks({resolve(name, context, next) {
    if (name.startsWith('.') && !/\.\w+$/.test(name)) name += '.js';
    return next(name, context);
}});
const {MC_STYLES: styles, MC_SPECS: specs, resolveScheme} =
    await import('../../../reference/Shirone/src/utils/mc-utils.ts');
const roles = Object.keys(resolveScheme(0,false,styles[0],specs[0]));
const hues = 360;
const rgb = Buffer.alloc(styles.length * specs.length * hues * 2 * roles.length * 3);
let offset = 0;
for (const style of styles)
    for (const spec of specs)
        for (let hue = 0; hue < hues; ++hue)
            for (const dark of [false,true]) {
                const colors = resolveScheme(hue,dark,style,spec);
                for (const key of roles) {
                    if (!colors[key]) throw Error([style,spec,key].join(' '));
                    offset += rgb.write(colors[key].slice(1),offset,'hex');
                }
            }
writeFileSync(new URL('ShironeSchemes.rgb',import.meta.url),rgb);
writeFileSync(new URL('ShironeSchemes.json',import.meta.url),JSON.stringify({styles,specs,roles},null,2)+'\n');
