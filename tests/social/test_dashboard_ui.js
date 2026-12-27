// Exercise the page script offline with a minimal DOM. This does not check CSS.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const html = fs.readFileSync(path.join(__dirname, '../../tools/social_dashboard/index.html'), 'utf8');
const code = html.split('<script>')[1].split('</script>')[0];

class Element {
  children = [];
  style = {};
  dataset = {};
  value = 'cooldown';
  setAttribute(key, value) { this[key] = value; }
  append(...nodes) { this.children.push(...nodes); }
  replaceChildren() { this.children = []; }
  get childElementCount() { return this.children.length; }
}

function openPage(protocol, feed) {
  const nodes = {};
  for (const [, id] of html.matchAll(/ id="([^"]+)"/g)) nodes[id] = new Element();
  const buttons = Array.from(html.matchAll(/ data-mode="([^"]+)"/g), ([, mode]) => {
    const button = new Element();
    button.dataset.mode = mode;
    return button;
  });
  const document = {
    getElementById: id => nodes[id],
    querySelectorAll: selector => { assert.equal(selector, 'button'); return buttons; },
    createElement: () => new Element()
  };
  const tasks = [];
  const requests = [];
  const context = {
    document, location: {protocol}, AbortController,
    setTimeout: (fn, ms) => { if (ms === 1000) tasks.push(fn); },
    clearTimeout() {},
    fetch: async (url, options) => {
      requests.push([url, options.headers['X-Wally-View']]);
      return {ok:true, json:async () => feed.shift()};
    }
  };
  vm.runInNewContext(code, context);
  return {nodes, buttons, requests, tasks};
}

async function test() {
  const {nodes, buttons, requests} = openPage('file:', []);
  assert.match(nodes.status.textContent, /Demo/);
  assert.equal(nodes.events.childElementCount, 7);
  buttons[1].onclick();
  assert.equal(nodes.events.childElementCount, 3);
  buttons[2].onclick();
  assert.equal(nodes.events.childElementCount, 4);
  buttons[0].onclick();
  for (const [, state] of html.matchAll(/<option value="([^"]+)"/g)) {
    nodes.scenario.value = state;
    nodes.scenario.onchange();
    assert.notEqual(nodes.state.textContent, 'Unexpected data');
  }
  assert.equal(nodes.delay.textContent, '—');
  assert.equal(requests.length, 0);

  const live = openPage('http:', [
    {state:'cooldown', remaining:30, played:1, blocked:1, events:[['played',520,640], ['no_face',0,0]]},
    {status:'stale_feed'}
  ]);
  await new Promise(resolve => setImmediate(resolve));
  assert.deepEqual(live.requests, [['/state','1']]);
  assert.equal(live.nodes.delay.textContent, '640 ms');
  assert.equal(live.nodes.tts.textContent, 'Speech prep 120 ms');
  assert.equal(live.nodes.events.childElementCount, 2);
  await live.tasks.shift()();
  assert.equal(live.nodes.delay.textContent, '—');
  assert.equal(live.nodes.state.textContent, 'Updates stopped');
  console.log('Dashboard logic passed for demo, filters, playback, interrupted candidate and stale data.');
}
test().catch(e => { console.error(e); process.exitCode = 1; });
