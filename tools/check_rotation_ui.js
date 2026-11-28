// Runs the actual rotation UI functions against a small DOM fixture.
// Does not compile firmware, connect to the device or call external APIs.
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const root = path.resolve(__dirname, '..');
const html = fs.readFileSync(path.join(root, 'web/index.html'), 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];
new vm.Script(script);
const ids = [...html.matchAll(/\bid="([^"]+)"/g)].map(x => x[1]);
assert.equal(ids.length, new Set(ids).size, 'HTML IDs must be unique');
class Element {
  constructor(tag) { this.tagName = tag; this.children = []; this.dataset = {}; this.attributes = {}; }
  append(...nodes) { this.children.push(...nodes); }
  appendChild(node) { this.append(node); }
  replaceChildren(...nodes) { this.children = nodes; }
  setAttribute(k, v) { this.attributes[k] = v; }
  focus() { this.focused = true; }
  all(tag) { return this.children.flatMap(n => n instanceof Element ? [...(n.tagName === tag ? [n] : []), ...n.all(tag)] : []); }
  querySelectorAll(tag) { return this.all(tag); }
  querySelector(selector) { const id = selector.match(/data-item="([^"]+)"/)[1]; return this.children.find(n => n.dataset?.item === id); }
}
const elements = Object.fromEntries(ids.map(id => [id, new Element('div')]));
const posts = [], messages = [];
let config = {};
const context = vm.createContext({
  document: { createElement: tag => new Element(tag), createTextNode: value => value },
  $: id => { assert(elements[id], 'Missing UI control: ' + id); return elements[id]; },
  api: async (url, body) => {
    assert.equal(url, '/api/config');
    if (body) { posts.push(JSON.parse(JSON.stringify(body))); config = JSON.parse(JSON.stringify(body)); }
    return { json: async () => config };
  },
  toast: message => messages.push(message),
  action: fn => { context.pendingAction = Promise.resolve().then(fn); },
  populate: c => context.populateRotation(c.rotation),
});
vm.runInContext(script.slice(script.indexOf('const ROTATION_ITEMS='), script.indexOf("document.querySelectorAll('[data-settings]').forEach(form=>")), context);
const plain = value => JSON.parse(JSON.stringify(value));
const run = source => vm.runInContext(source, context);
const rows = () => elements.rotationList.children;
const buttons = row => row.all('button');
const selected = () => plain(run('rotationPayload(rotationDraft).rotation'));
const keys = plain(run('ROTATION_ITEMS.map(x=>x[0])'));
const firmwareKeys = fs.readFileSync(path.join(root, 'include/Rotation.h'), 'utf8')
  .match(/KEYS\[\] = \{([^}]+)\}/)[1].match(/"[^"]+"/g).map(s => JSON.parse(s));
assert.deepEqual(keys, firmwareKeys, 'UI and firmware IDs must match');
assert.deepEqual(plain(run("legacyRotationIds({clock:true,date:true,weather:true,humidity:true,airQuality:true,art:true})")),
  ['clock','date','temp','forecast','low','high','humidity','aqi','airlevel','pm25','art']);
assert.deepEqual(plain(run("legacyRotationIds({clock:false,date:false,weather:false,art:true})")), ['art']);
assert.deepEqual(plain(run("legacyRotationIds({mode:'weather',humidity:true,airQuality:false})")),
  ['temp','forecast','low','high','humidity']);
assert.deepEqual(plain(run('legacyRotationIds({})')), ['clock']);
context.populateRotation(keys);
assert.equal(selected().length, 15);
context.populateRotation(['tomorrow','clock']);
assert.deepEqual(selected(), ['tomorrow','clock'], 'Tomorrow can be selected and ordered');
assert(rows()[0].all('small')[0].textContent.includes('9 秒'));
context.populateRotation(['text']);
assert.deepEqual(selected(), ['text'], 'Text-only playback is valid');
context.populateRotation(['humidity', 'clock', 'aqi']);
assert.equal(rows().length, 15);
assert.deepEqual(selected(), ['humidity', 'clock', 'aqi']);
assert(buttons(rows()[0])[0].disabled);
assert(buttons(rows().at(-1))[1].disabled);
buttons(rows()[2])[0].onclick();
assert.deepEqual(selected(), ['humidity', 'aqi', 'clock'], 'Move changes actual playback order');
const humidity = rows()[0].all('input')[0];
humidity.checked = false; humidity.onchange();
assert.deepEqual(selected(), ['aqi', 'clock'], 'Unchecked rows are excluded');
buttons(rows()[0])[1].onclick();
assert.deepEqual(selected(), ['aqi', 'clock'], 'Moving unchecked rows does not add them');
run('rotationDraft=buildRotationDraft([])');
assert.throws(() => run('rotationPayload(rotationDraft)'), /至少勾选/);
context.populateRotation(['aqi', 'clock', 'aqi', 'invalid']);
assert.deepEqual(selected(), ['aqi', 'clock']);
(async () => {
  elements.rotationForm.onsubmit({ preventDefault() {} });
  await context.pendingAction;
  assert.deepEqual(posts[0], { rotation: ['aqi', 'clock'], mode: 'auto' });
  assert.deepEqual(selected(), ['aqi', 'clock'], 'Saved order survives re-population');
  const beforeReset = posts.length;
  elements.rotationDefault.onclick();
  assert.equal(posts.length, beforeReset, 'Reset is only applied when saved');
  assert.deepEqual(selected(), plain(run('DEFAULT_ROTATION')));
  assert.equal(selected().length, 11);
  assert(messages.some(x => x.includes('已启用自动轮播')));
  elements.applyMikuPreset.onclick();
  await context.pendingAction;
  assert.deepEqual(posts.at(-1), {theme:'miku',mode:'auto',rotation:['clock','clockfull','temp','humidity','aqi','tomorrow']});
  assert.deepEqual(selected(), ['clock','clockfull','temp','humidity','aqi','tomorrow']);
  console.log('PASS: actual UI selection, reordering, boundary buttons, empty-list rejection, save/reload and default reset; firmware IDs match');
})().catch(error => { console.error(error); process.exitCode = 1; });
