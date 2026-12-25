const $ = id => document.getElementById(id);
const BASE = 'PUKEY_GODDESS_SHOT_TRICK-Windows';
const EXPECTED = ['pak', 'ucas', 'utoc'].map(e => `${BASE}.${e}`);
const TOOLS = {
  ffmpeg: 'lib/ffmpeg-core.wasm', decode: 'tools/decode.wasm', tex3ds: 'tools/tex3ds.wasm',
  decor: 'tools/decor.wasm', room: 'tools/room.wasm', manifest: 'tools/manifest.wasm',
};
const SCRIPTS = ['bridge.py', 'convert.py', 'iostore.py', 'package.py', 'pak.py', 'scene.py', 'sound.py', 'texture.py'];

const chosen = new Map();
let running = false;

const show = id => { for (const s of ['choose', 'work', 'done', 'error']) $(s).hidden = s !== id; };
const progress = (part, text) => { $('bar').value = part; $('status').textContent = text; };

function listExpected() {
  $('expected').replaceChildren(...EXPECTED.map(name => {
    const li = document.createElement('li');
    li.textContent = name;
    li.classList.toggle('ok', chosen.has(name));
    return li;
  }));
}

function receive(files) {
  if (running) return;
  for (const f of files) if (EXPECTED.includes(f.name)) chosen.set(f.name, f);
  listExpected();
  if (chosen.size === EXPECTED.length) convert();
}

async function walk(entry) { // folder dropped on the page
  if (entry.isFile) return [await new Promise((yes, no) => entry.file(yes, no))];
  const reader = entry.createReader(), all = [];
  for (;;) {
    const batch = await new Promise((yes, no) => reader.readEntries(yes, no));
    if (!batch.length) break;
    all.push(...batch);
  }
  return (await Promise.all(all.map(walk))).flat();
}

class Helper {
  constructor() {
    this.worker = new Worker('worker.js', { type: 'module' });
    this.waiting = new Map();
    this.next = 0;
    this.worker.onmessage = ({ data }) => {
      const { yes, no } = this.waiting.get(data.id);
      this.waiting.delete(data.id);
      data.error === undefined ? yes(data.result) : no(new Error(data.error));
    };
    this.worker.onerror = e => {
      for (const { no } of this.waiting.values()) no(new Error(e.message || 'A conversion tool did not start.'));
      this.waiting.clear();
    };
  }
  ask(action, message = {}) {
    const id = this.next++;
    return new Promise((yes, no) => {
      this.waiting.set(id, { yes, no });
      this.worker.postMessage({ id, action, ...message });
    });
  }
}

async function download(address, count) {
  const r = await fetch(address);
  if (!r.ok) throw new Error(`Download failed: ${address} (${r.status})`);
  const chunks = [];
  for (const reader = r.body.getReader();;) {
    const { done, value } = await reader.read();
    if (done) break;
    chunks.push(value);
    count?.(value.length);
  }
  return new Uint8Array(await new Blob(chunks).arrayBuffer());
}

async function convert() {
  running = true;
  show('work');
  const helpers = [];
  try {
    progress(0, 'Loading the tools…');
    let received = 0;
    const count = n => { received += n; progress(0, `Loading the tools… ${(received / 1e6).toFixed(0)} MB`); };
    const [modules, scripts] = await Promise.all([
      Promise.all(Object.entries(TOOLS).map(async ([name, address]) => {
        const bytes = await download(address, count);
        return [name, name === 'ffmpeg' || name === 'decode' ? await WebAssembly.compile(bytes) : bytes]; // see worker.js
      })),
      Promise.all(SCRIPTS.map(async name => [name, new TextDecoder().decode(await download('python/' + name))])),
    ]);
    const setup = { modules: Object.fromEntries(modules), scripts: Object.fromEntries(scripts), game: [...chosen.values()] };

    // Each worker takes about 500 MB of memory: four at most, two on a small PC.
    const number = Math.max(1, Math.min(navigator.deviceMemory < 8 ? 2 : 4, Math.floor((navigator.hardwareConcurrency || 4) / 2)));
    progress(0, 'Reading the game…');
    for (let i = 0; i < number; ++i) helpers.push(new Helper());
    const [{ steps }] = await Promise.all(helpers.map(h => h.ask('start', setup)));

    // The 3D bar is by far the longest step: it goes first.
    const queue = steps.map((name, number) => ({ name, number })).sort((a, b) => (b.name === '3D bar') - (a.name === '3D bar'));
    const lines = [], files = [], active = new Map();
    let finished = 0;
    const update = () => progress(finished / (steps.length + 1), `${finished} of ${steps.length} steps. In progress: ${[...new Set(active.values())].join(', ')}`);
    await Promise.all(helpers.map(async (h, i) => {
      for (let step; (step = queue.shift());) {
        active.set(i, step.name);
        update();
        const r = await h.ask('job', { number: step.number });
        if (r.line) lines[step.number] = r.line;
        files.push(...r.files);
        ++finished;
        active.delete(i);
        if (active.size) update();
      }
    }));
    progress(steps.length / (steps.length + 1), 'Creating the zip…');
    const { zip } = await helpers[0].ask('finish', { lines: lines.filter(Boolean), files });
    $('download').href = URL.createObjectURL(new Blob([zip], { type: 'application/zip' }));
    show('done');
    $('download').focus();
  } catch (e) {
    console.error(e);
    const text = String(e?.message || e);
    $('message').textContent = /memory|allocation/i.test(text)
      ? 'The browser is out of memory. Close the other tabs and programs, then start again.'
      : text.includes('Traceback') // converter error: almost always the game's files
        ? 'The game’s files are not the expected ones. Verify them in Steam (right-click the game, Properties, Installed Files), then start again. If the error comes back, the game has probably been updated since this tool was released.'
        : 'An unexpected error occurred. Start again, or try an up-to-date Chrome, Edge or Firefox.';
    $('detail').textContent = text;
    show('error');
  } finally {
    for (const h of helpers) h.worker.terminate();
    running = false;
  }
}

$('files-button').onclick = () => $('files').click();
$('folder-button').onclick = () => $('folder').click();
for (const id of ['files', 'folder']) $(id).onchange = e => { receive([...e.target.files]); e.target.value = ''; };
$('restart').onclick = () => { chosen.clear(); listExpected(); show('choose'); };
addEventListener('dragover', e => { e.preventDefault(); $('drop').classList.add('over'); });
addEventListener('dragleave', e => { if (!e.relatedTarget) $('drop').classList.remove('over'); });
addEventListener('drop', async e => {
  e.preventDefault();
  $('drop').classList.remove('over');
  const entries = [...e.dataTransfer.items].map(i => i.webkitGetAsEntry?.()).filter(Boolean);
  receive((await Promise.all(entries.map(walk))).flat());
});
addEventListener('beforeunload', e => { if (running) e.preventDefault(); });
listExpected();
