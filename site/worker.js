// A conversion worker: Python (Pyodide), ffmpeg and the port's tools, all in WebAssembly.
import { loadPyodide } from './lib/pyodide.mjs';
import createFFmpeg from './lib/ffmpeg-core.js';
import createTex3ds from './tools/tex3ds.js';
import createDecor from './tools/decor.js';
import createRoom from './tools/room.js';
import createManifest from './tools/manifest.js';

const TOOLS = { tex3ds: createTex3ds, decor: createDecor, room: createRoom, manifest: createManifest };
const ROOT = '/w', INPUT = ROOT + '/input', OUTPUT = ROOT + '/output';
const loaded = {};
let modules, py, bridge, decode, ffmpeg, log = [];
const note = text => { log.push(text); if (log.length > 200) log.shift(); };

const instantiate = module => (imports, ready) => {
  const instance = new WebAssembly.Instance(module, imports);
  ready(instance, module);
  return instance.exports;
};

function* listFiles(FS, folder) {
  for (const name of FS.readdir(folder)) {
    if (name === '.' || name === '..') continue;
    const path = folder + '/' + name;
    if (FS.isDir(FS.stat(path).mode)) yield* listFiles(FS, path);
    else yield path;
  }
}

function copy(from, to, path) {
  to.mkdirTree(path.slice(0, path.lastIndexOf('/')));
  to.writeFile(path, from.readFile(path));
}

// Each tool has its own in-memory disk: the named files are copied to it, then the new ones are copied back.
function withFiles(FS, args, start) {
  const P = py.FS, known = new Set();
  FS.mkdirTree(ROOT);
  for (const arg of args) {
    if (!arg.startsWith(ROOT + '/')) continue;
    const { exists, object } = P.analyzePath(arg);
    if (!exists) FS.mkdirTree(arg.slice(0, arg.lastIndexOf('/')));
    else for (const f of P.isDir(object.mode) ? listFiles(P, arg) : [arg]) { copy(P, FS, f); known.add(f); }
  }
  const code = start();
  let output;
  for (const f of [...listFiles(FS, ROOT)]) {
    if (f === OUTPUT) output = FS.readFile(f);
    else if (f !== INPUT && !known.has(f)) copy(FS, P, f);
    FS.unlink(f);
  }
  return { code, output, log: log.join('\n') };
}

function runDecode([what, ...sizes], data) {
  const { memory, reserve, release, size, oodle, bc7 } = decode.exports;
  const input = reserve(data.length);
  new Uint8Array(memory.buffer, input, data.length).set(data);
  const p = what === 'oodle' ? oodle(input, data.length) : bc7(input, data.length, ...sizes.map(Number));
  const n = size(), output = new Uint8Array(memory.buffer, p, n).slice();
  release(input, data.length);
  release(p, n);
  return { code: 0, output, log: '' };
}

function run(name, args, data) {
  log = [];
  if (name === 'decode') return runDecode(args, data);
  if (name === 'ffmpeg') {
    args = args.map((a, i) => a !== '-' ? a : args[i - 1] === '-i' ? INPUT : OUTPUT);
    const ffmpeg = readyFFmpeg();
    return withFiles(ffmpeg.FS, args, () => {
      if (data) ffmpeg.FS.writeFile(INPUT, data);
      const code = ffmpeg.exec(...args);
      ffmpeg.reset();
      return code;
    });
  }
  // Loaded only once, from its bytes: the only way to get the tool without waiting.
  const tool = loaded[name] ??= TOOLS[name]({ wasmBinary: modules[name], print: note, printErr: note });
  return withFiles(tool.FS, args, () => tool.callMain(args));
}

// ffmpeg does not give all its memory back between calls and ends up crashing: it is replaced regularly.
// Providing the instance without waiting makes the object usable as soon as createFFmpeg returns.
let calls = 0;
function readyFFmpeg() {
  if (!ffmpeg || ++calls > 40) {
    ffmpeg = { instantiateWasm: instantiate(modules.ffmpeg) };
    createFFmpeg(ffmpeg);
    ffmpeg.setLogger(({ message }) => note(message));
    calls = 1;
  }
  return ffmpeg;
}

const ACTIONS = {
  async start(m) {
    modules = m.modules;
    decode = new WebAssembly.Instance(modules.decode, {});
    py = await loadPyodide({ indexURL: new URL('./lib/', import.meta.url).href });
    py.registerJsModule('tools', { run });
    py.FS.mkdirTree('/code');
    for (const [name, text] of Object.entries(m.scripts)) py.FS.writeFile('/code/' + name, text);
    const paks = '/game/PUKEY_GODDESS_SHOT_TRICK/Content/Paks';
    py.FS.mkdirTree(paks);
    py.FS.mount(py.FS.filesystems.WORKERFS, { files: m.game }, paks); // read as needed, never loaded whole
    py.runPython("import sys; sys.path.insert(0, '/code')");
    bridge = py.pyimport('bridge');
    return { steps: bridge.start('/game') };
  },
  async job(m) {
    const line = bridge.run_job(m.number);
    return { line, files: [...listFiles(py.FS, '/w/out')].map(name => ({ name, bytes: py.FS.readFile(name) })) };
  },
  async finish(m) {
    bridge.clear();
    for (const { name, bytes } of m.files) py.FS.writeFile(name, bytes);
    return { zip: py.FS.readFile(bridge.finish(py.toPy(m.lines))) };
  },
};

onmessage = async ({ data }) => {
  try {
    postMessage({ id: data.id, result: await ACTIONS[data.action](data) });
  } catch (e) {
    postMessage({ id: data.id, error: String(e?.message || e) });
  }
};
