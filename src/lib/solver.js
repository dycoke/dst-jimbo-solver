import { binom, cardIndex, popcount } from './cards.js';

const R1_AVAIL = 47;
const R1_CHUNK_TARGET = 120000;
const SORT_EPS = 1e-9;

export class SolverPool {
  constructor(workerCount) {
    this.nextId = 1;
    this.workers = [];
    for (let i = 0; i < workerCount; i++) {
      const workerUrl = `${import.meta.env.BASE_URL}worker.js`;
      const w = new Worker(workerUrl);
      const rec = { w, pending: new Map(), readyResolve: null };
      rec.readyPromise = new Promise((resolve) => {
        rec.readyResolve = resolve;
      });
      w.onmessage = (event) => {
        const msg = event.data;
        if (msg.type === 'ready') {
          rec.readyResolve();
          return;
        }
        if (msg.type === 'result') {
          const callback = rec.pending.get(msg.id);
          if (callback) {
            rec.pending.delete(msg.id);
            callback(msg.data);
          }
        }
      };
      this.workers.push(rec);
    }
  }

  ready() {
    return Promise.all(this.workers.map((record) => record.readyPromise));
  }

  call(record, msg) {
    const id = this.nextId++;
    msg.id = id;
    return new Promise((resolve) => {
      record.pending.set(id, resolve);
      record.w.postMessage(msg);
    });
  }

  round1Chunks() {
    const chunks = [];
    for (let keepBits = 0; keepBits < 32; keepBits++) {
      const d1 = 5 - popcount(keepBits);
      if (d1 === 0) {
        chunks.push({ keepBits, ps: 0, pe: 1, weight: 1 });
        continue;
      }
      const lastFirst = R1_AVAIL - d1;
      let start = 0;
      let acc = 0;
      for (let p = 0; p <= lastFirst; p++) {
        acc += binom(R1_AVAIL - 1 - p, d1 - 1);
        if (acc >= R1_CHUNK_TARGET || p === lastFirst) {
          chunks.push({ keepBits, ps: start, pe: p + 1, weight: acc });
          start = p + 1;
          acc = 0;
        }
      }
    }
    chunks.sort((a, b) => b.weight - a.weight);
    return chunks;
  }

  async solveRound1(joker, hand, chips, mult, onProgress) {
    await this.ready();
    const chunks = this.round1Chunks();
    const totalWeight = chunks.reduce((sum, chunk) => sum + chunk.weight, 0);
    const acc = new Map();
    let doneWeight = 0;
    let next = 0;

    const runWorker = async (record) => {
      while (next < chunks.length) {
        const chunk = chunks[next++];
        const result = await this.call(record, {
          type: 'chunk',
          joker,
          hand,
          chips,
          mult,
          keepBits: chunk.keepBits,
          ps: chunk.ps,
          pe: chunk.pe,
        });
        if (result.error) throw new Error(result.error);
        const current = acc.get(result.keepBits) || { sum: 0, count: 0 };
        current.sum += result.sumEv;
        current.count += result.count;
        acc.set(result.keepBits, current);
        doneWeight += chunk.weight;
        onProgress?.(doneWeight / totalWeight);
      }
    };

    await Promise.all(this.workers.map(runWorker));
    return this.finalizeRound1(acc, hand);
  }

  finalizeRound1(acc, hand) {
    const sorted = hand.trim().split(/\s+/).sort((a, b) => cardIndex(a) - cardIndex(b));
    const moves = [];
    for (const [keepBits, value] of acc) {
      const keep = [];
      const discard = [];
      for (let i = 0; i < 5; i++) {
        if (keepBits & (1 << i)) keep.push(sorted[i]);
        else discard.push(sorted[i]);
      }
      let mask = 0n;
      for (const card of discard) mask |= 1n << BigInt(cardIndex(card));
      moves.push({
        keepBits,
        keep,
        discard,
        discardCount: discard.length,
        mask,
        ev: value.count ? value.sum / value.count : -Infinity,
        count: value.count,
      });
    }
    moves.sort((x, y) => {
      if (Math.abs(x.ev - y.ev) > SORT_EPS) return y.ev - x.ev;
      if (x.discardCount !== y.discardCount) return x.discardCount - y.discardCount;
      return x.mask < y.mask ? -1 : x.mask > y.mask ? 1 : 0;
    });
    return moves;
  }

  async solveRound2(joker, hand, dead, prevKept, chips, mult) {
    await this.ready();
    const result = await this.call(this.workers[0], {
      type: 'solve',
      round: 2,
      joker,
      hand,
      dead,
      prevKept,
      chips,
      mult,
      top: 32,
    });
    if (result.error) throw new Error(result.error);
    return result.moves.map((move) => ({
      keep: move.keep,
      discard: move.discard,
      ev: move.ev,
      count: move.count,
      discardCount: move.discard.length,
    }));
  }

  async applyDiscard(joker, round, keep, discard, prevKept, chips, mult) {
    await this.ready();
    const result = await this.call(this.workers[0], {
      type: 'apply',
      joker,
      round,
      keep,
      discard,
      prevKept,
      chips,
      mult,
    });
    if (result.error) throw new Error(result.error);
    return result;
  }

  async scoreFinal(joker, hand, chips, mult) {
    await this.ready();
    const result = await this.call(this.workers[0], { type: 'score', joker, hand, chips, mult });
    if (result.error) throw new Error(result.error);
    return result;
  }
}
