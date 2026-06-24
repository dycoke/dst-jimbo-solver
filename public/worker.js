// Solver worker: loads the WASM module and answers solve requests.
// One blocking WASM call runs at a time (the worker thread is dedicated to it),
// so the main UI thread stays responsive.

importScripts('balatro.js');

let Module = null;
const modPromise = createBalatroModule().then((m) => {
  Module = m;
  postMessage({ type: 'ready' });
});

onmessage = async (e) => {
  const msg = e.data;
  if (!Module) await modPromise;
  let out;
  try {
    switch (msg.type) {
      case 'chunk':
        out = Module.solveRound1ChunkJSON(msg.joker, msg.hand, msg.chips, msg.mult,
                                          msg.keepBits, msg.ps, msg.pe);
        break;
      case 'solve':
        out = Module.solveJSON(msg.joker, msg.round, msg.hand, msg.dead || '',
                               msg.prevKept || '', msg.chips, msg.mult, msg.top || 32);
        break;
      case 'apply':
        out = Module.applyDiscardJSON(msg.joker, msg.round, msg.keep, msg.discard,
                                      msg.prevKept || '', msg.chips, msg.mult);
        break;
      case 'score':
        out = Module.scoreFinalJSON(msg.joker, msg.hand, msg.chips, msg.mult);
        break;
      case 'memstat':
        out = JSON.stringify({ wasmBytes: Module.wasmHeapBytes() });
        break;
      default:
        out = JSON.stringify({ error: 'unknown message type' });
    }
    postMessage({ type: 'result', id: msg.id, data: JSON.parse(out) });
  } catch (err) {
    postMessage({ type: 'result', id: msg.id, data: { error: String(err) } });
  }
};
