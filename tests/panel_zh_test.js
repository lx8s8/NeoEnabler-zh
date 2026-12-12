// Check both embedded clock refresh scripts against the /status contract.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const source = fs.readFileSync('src/manager.c', 'utf8');

async function clockPage(id) {
    const start = source.indexOf('static void serve_' + id + '_page(');
    assert(start > 0);
    const html = source.slice(start, source.indexOf('</body></html>', start));
    assert(html.includes('当前 ' + id.toUpperCase() + ' 频率'));
    for (const button of ['开启加速', '关闭加速', '保存设置']) assert(html.includes(button));
    const script = html.split('<script>')[1].split('</script>')[0].replace(/"\s*"/g, '');
    const fields = {};
    const field = key => fields[id + '-' + key];
    const document = { getElementById(key) {
        return fields[key] ??= {addEventListener(event, f) { this[event] = f; }};
    }};
    let refresh, status = {state: 'waiting', label: '等待游戏', current_mhz: null,
                           previous_mhz: null, detail: '等待 PS4 游戏启动。'};
    const fetch = async url => {
        if (!status) throw new Error('offline');
        assert.equal(url, '/' + id + '/status');
        return {ok: true, json: async () => status};
    };
    vm.runInNewContext(script, {document, window: {}, fetch, setInterval(f) { refresh = f; }});
    await refresh();
    assert.equal(field('state').textContent, '等待游戏');
    assert.equal(field('current').textContent, '不可用');
    assert.equal(field('previous').textContent, '尚未记录');
    status = {state: 'enabled', label: '已生效', applied: true,
              current_mhz: 2200, previous_mhz: 1800, detail: '测试状态'};
    await refresh();
    assert.equal(field('current').textContent, '2200 MHz');
    assert.equal(field('previous').textContent, '1800 MHz');
    assert.equal(field('state').className, 'state on');
    assert.equal(field('state').textContent, '已生效');
    assert.equal(field('detail').textContent, status.detail);
    status = null;
    await refresh();
    assert.equal(field('current').textContent, '连接已断开');
}

// Binary search in zh_patch_text uses strcmp. Enforce strict UTF-8 byte order.
const catalog = fs.readFileSync('src/patch_text_zh.h', 'utf8');
const translations = new Map();
let previous;
for (const row of catalog.split('\n').filter(line => line.startsWith('        { "'))) {
    const [key, value] = JSON.parse('[' + row.slice(row.indexOf('{') + 1, row.lastIndexOf('}')) + ']');
    if (previous) assert(Buffer.compare(Buffer.from(previous), Buffer.from(key)) < 0, key);
    previous = key;
    assert(value && !value.includes('undefined'));
    translations.set(key, value);
}
assert.match(translations.get('Native 4K (PS4 Pro mode)'), /原生 4K/);
assert.match(translations.get('3840x2160 instead of 1920x2160'), /1920×2160/);
assert(translations.has('【1.10 实验 · 沿用 1.09】1440p (PS4 Pro mode)'));
Promise.all(['cpu', 'gpu'].map(clockPage)).then(() => {
    console.log('PASS CPU/GPU Chinese labels, live updates, offline state and UI dictionary');
}).catch(error => { console.error(error); process.exitCode = 1; });
