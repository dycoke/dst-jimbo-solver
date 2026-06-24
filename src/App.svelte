<script>
  import { onMount } from 'svelte';
  import CardFace from './lib/CardFace.svelte';
  import MiniCards from './lib/MiniCards.svelte';
  import { fmt, isRedSuit, RANKS, SUITS, SUIT_SYM, symbol } from './lib/cards.js';
  import { JOKERS } from './lib/jokers.js';
  import { SolverPool } from './lib/solver.js';

  const DARK_MODE = 'dark';
  const LIGHT_MODE = 'light';
  const base = import.meta.env.BASE_URL;
  const currentYear = new Date().getFullYear();

  let mode = LIGHT_MODE;
  let pool = null;
  let phase = 'joker';
  let joker = null;
  let round = 1;
  let chips = 0;
  let mult = 0;
  let dead = [];
  let prevKept = [];
  let slots = [null, null, null, null, null];
  let locked = [false, false, false, false, false];
  let activeSlot = 0;
  let moves = [];
  let best = null;
  let discardSel = new Set();
  let finalScore = null;
  let busy = false;
  let overlayText = '';
  let overlayDeterminate = false;
  let progress = 0;
  let targetProgress = 0;
  let progressTimer = null;
  let error = '';

  $: filled = slots.every(Boolean);
  $: selectedDiscard = [...discardSel].map((index) => slots[index]);
  $: topMoves = moves.slice(0, 5);

  onMount(() => {
    const saved = localStorage.getItem('jimbo-theme');
    const prefersDark = window.matchMedia?.('(prefers-color-scheme: dark)').matches;
    applyTheme(saved || (prefersDark ? DARK_MODE : LIGHT_MODE));
    pool = new SolverPool(workerCount());
  });

  function publicPath(path) {
    return `${base}${path}`;
  }

  function workerCount() {
    return Math.max(1, Math.min(4, navigator.hardwareConcurrency || 4));
  }

  function applyTheme(nextMode) {
    mode = nextMode;
    document.documentElement.setAttribute('data-theme', nextMode);
    localStorage.setItem('jimbo-theme', nextMode);
  }

  function toggleTheme() {
    applyTheme(mode === DARK_MODE ? LIGHT_MODE : DARK_MODE);
  }

  function roundLabel() {
    if (round === 1) return 'Round 1';
    if (round === 2) return 'Round 2';
    return 'Final';
  }

  function screenTitle() {
    if (phase === 'joker') return 'Joker';
    if (phase === 'result') return roundLabel();
    if (phase === 'score') return 'Score';
    return roundLabel();
  }

  function usedSet() {
    const set = new Set(dead);
    for (const card of slots) if (card) set.add(card);
    return set;
  }

  function sameSet(a, b) {
    if (a.length !== b.length) return false;
    const bSet = new Set(b);
    return a.every((card) => bSet.has(card));
  }

  function pickJoker(nextJoker) {
    if (!nextJoker.supported || busy) return;
    joker = nextJoker;
    chips = nextJoker.startChips || 0;
    mult = 0;
    dead = [];
    prevKept = [];
    round = 1;
    slots = [null, null, null, null, null];
    locked = [false, false, false, false, false];
    activeSlot = 0;
    moves = [];
    best = null;
    discardSel = new Set();
    finalScore = null;
    error = '';
    phase = 'input';
  }

  function clickSlot(index) {
    if (busy || locked[index]) return;
    if (slots[index]) {
      slots[index] = null;
      slots = [...slots];
    }
    activeSlot = index;
  }

  function placeCard(card) {
    if (busy || usedSet().has(card)) return;
    let index = activeSlot;
    if (index == null || index < 0 || slots[index] || locked[index]) {
      index = slots.findIndex((slot, slotIndex) => !slot && !locked[slotIndex]);
    }
    if (index < 0) return;
    slots[index] = card;
    slots = [...slots];
    activeSlot = slots.findIndex((slot, slotIndex) => !slot && !locked[slotIndex]);
  }

  function removeCard(card) {
    if (busy) return;
    const index = slots.findIndex((slot, slotIndex) => slot === card && !locked[slotIndex]);
    if (index < 0) return;
    slots[index] = null;
    slots = [...slots];
    activeSlot = index;
  }

  function toggleDiscard(index) {
    if (busy || !slots[index]) return;
    const next = new Set(discardSel);
    if (next.has(index)) next.delete(index);
    else next.add(index);
    discardSel = next;
  }

  function pickMove(move) {
    const next = new Set();
    slots.forEach((card, index) => {
      if (move.discard.includes(card)) next.add(index);
    });
    discardSel = next;
  }

  function showOverlay(text, determinate = false) {
    overlayText = text;
    overlayDeterminate = determinate;
    progress = 0;
    targetProgress = 0;
    busy = true;
    if (determinate) startProgressSmoothing();
  }

  function hideOverlay() {
    stopProgressSmoothing();
    busy = false;
    overlayText = '';
    overlayDeterminate = false;
  }

  function startProgressSmoothing() {
    stopProgressSmoothing();
    progressTimer = window.setInterval(() => {
      if (progress >= 99 && targetProgress < 100) return;
      const gap = targetProgress - progress;
      if (gap > 0.5) {
        progress = Math.min(targetProgress, progress + Math.max(0.35, gap * 0.18));
      } else if (targetProgress < 96) {
        progress = Math.min(96, progress + 0.08);
      }
    }, 80);
  }

  function stopProgressSmoothing() {
    if (!progressTimer) return;
    window.clearInterval(progressTimer);
    progressTimer = null;
  }

  async function solveRound() {
    if (!pool || !joker || !filled) return;
    const hand = slots.join(' ');
    error = '';
    try {
      let nextMoves;
      if (round === 1) {
        showOverlay('Solving round 1', true);
        nextMoves = await pool.solveRound1(joker.id, hand, chips, mult, (value) => {
          targetProgress = Math.max(targetProgress, Math.round(value * 100));
        });
        targetProgress = 100;
        progress = 100;
      } else {
        showOverlay('Solving round 2');
        nextMoves = await pool.solveRound2(
          joker.id,
          hand,
          dead.join(' '),
          prevKept.join(' '),
          chips,
          mult,
        );
      }
      moves = nextMoves;
      best = nextMoves[0];
      const nextDiscard = new Set();
      slots.forEach((card, index) => {
        if (best.discard.includes(card)) nextDiscard.add(index);
      });
      discardSel = nextDiscard;
      phase = 'result';
    } catch (err) {
      error = `Solver error: ${err.message}`;
    } finally {
      hideOverlay();
    }
  }

  async function advance() {
    if (!pool || !joker) return;
    const keepIndexes = [0, 1, 2, 3, 4].filter((index) => !discardSel.has(index));
    const discardIndexes = [...discardSel];
    const keepCards = keepIndexes.map((index) => slots[index]);
    const discardCards = discardIndexes.map((index) => slots[index]);
    const roundNumber = round;
    const hasRedraw = discardCards.length > 0;

    error = '';
    showOverlay('Updating');
    try {
      const result = await pool.applyDiscard(
        joker.id,
        roundNumber,
        keepCards.join(' '),
        discardCards.join(' '),
        prevKept.join(' '),
        chips,
        mult,
      );
      chips = result.chips;
      mult = result.mult;
    } catch (err) {
      error = `Solver error: ${err.message}`;
      hideOverlay();
      return;
    }
    hideOverlay();

    dead = [...dead, ...discardCards];
    prevKept = keepCards;

    const nextSlots = [...slots];
    const nextLocked = [false, false, false, false, false];
    for (let i = 0; i < 5; i++) {
      if (discardSel.has(i)) nextSlots[i] = null;
      else nextLocked[i] = true;
    }

    slots = nextSlots;
    locked = nextLocked;
    activeSlot = nextSlots.findIndex((card, index) => !card && !nextLocked[index]);
    discardSel = new Set();
    round = roundNumber === 1 ? 2 : 'final';

    if (!hasRedraw) {
      if (round === 2) {
        await solveRound();
        return;
      }
      await calcScore();
      return;
    }

    if (round === 'final' && slots.every(Boolean)) {
      await calcScore();
      return;
    }
    phase = 'input';
  }

  async function calcScore() {
    if (!pool || !joker || !filled) return;
    error = '';
    showOverlay('Scoring');
    try {
      const result = await pool.scoreFinal(joker.id, slots.join(' '), chips, mult);
      finalScore = result;
      chips = result.totalChips;
      mult = result.totalMult;
      phase = 'score';
    } catch (err) {
      error = `Solver error: ${err.message}`;
    } finally {
      hideOverlay();
    }
  }

  function primaryAction() {
    if (round === 'final') return calcScore();
    return solveRound();
  }

  function restart() {
    if (busy) return;
    phase = 'joker';
    joker = null;
    round = 1;
    chips = 0;
    mult = 0;
    dead = [];
    prevKept = [];
    slots = [null, null, null, null, null];
    locked = [false, false, false, false, false];
    activeSlot = 0;
    moves = [];
    best = null;
    discardSel = new Set();
    finalScore = null;
    error = '';
  }
</script>

<svelte:head>
  <title>{screenTitle()} - JIMBO Solver</title>
</svelte:head>

<div class="shell">
  <header class="topbar">
    <button class="wordmark" type="button" onclick={restart} disabled={busy}>JIMBO Solver</button>
    <div class="top-actions">
      <button class="icon-action" type="button" aria-label="Toggle theme" onclick={toggleTheme}>
        {#if mode === DARK_MODE}
          <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
            <path d="M12 3a6 6 0 0 0 9 9 9 9 0 1 1-9-9Z" />
          </svg>
        {:else}
          <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
            <circle cx="12" cy="12" r="4" />
            <path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M6.34 17.66l-1.41 1.41M19.07 4.93l-1.41 1.41" />
          </svg>
        {/if}
      </button>
    </div>
  </header>

  <main class="workspace">
    {#if phase !== 'joker' && joker}
      <div class="hud-slot">
        <section class="hud" aria-label="Run status">
          <div class="hud-joker">
            <img src={publicPath(`assets/jokers/Joker_${joker.file}.png`)} alt="" />
            <span>{joker.name}</span>
          </div>
          <div class="hud-stat"><span>Chips</span><b>{chips}</b></div>
          <div class="hud-stat"><span>Mult</span><b>{mult}</b></div>
          <div class="hud-round">{roundLabel()}</div>
          {#if dead.length}
            <div class="dead-row" aria-label="Discarded cards">
              {#each dead as card}
                <span class:red={isRedSuit(card)}>{symbol(card)}</span>
              {/each}
            </div>
          {/if}
        </section>
      </div>
    {/if}

    {#if error}
      <p class="error">{error}</p>
    {/if}

    <div class="view-frame">
      {#if phase === 'joker'}
        <section class="panel panel-jokers">
          <div class="section-head">
            <h1>Select Joker</h1>
          </div>
          <div class="joker-grid">
            {#each JOKERS as item}
              <button
                class:unsupported={!item.supported}
                class="joker-card"
                type="button"
                disabled={!item.supported || busy}
                onclick={() => pickJoker(item)}
              >
                <img src={publicPath(`assets/jokers/Joker_${item.file}.png`)} alt={item.name} />
                <span>{item.name}</span>
                {#if !item.supported}<small>Unavailable</small>{/if}
              </button>
            {/each}
          </div>
        </section>
      {:else if phase === 'input'}
        <section class="panel">
          <div class="section-head">
            <h1>{round === 'final' ? 'Final Draw' : 'Enter Hand'}</h1>
          </div>

          <div class="hand-row" aria-label="Current hand">
            {#each slots as card, index}
              <CardFace
                {card}
                active={activeSlot === index}
                locked={locked[index]}
                disabled={busy || locked[index]}
                label={card ? `Clear ${symbol(card)}` : `Select slot ${index + 1}`}
                onClick={() => clickSlot(index)}
              />
            {/each}
          </div>

          <div class="palette" aria-label="Card picker">
            {#each SUITS as suit}
              <div class="palette-row">
                <span class:red={suit === 'H' || suit === 'D'}>{SUIT_SYM[suit]}</span>
                {#each RANKS as rank}
                  {@const card = `${rank}${suit}`}
                  {@const usedIndex = slots.indexOf(card)}
                  {@const usedLocked = usedIndex >= 0 && locked[usedIndex]}
                  <button
                    class:red={isRedSuit(card)}
                    class:dead-card={dead.includes(card)}
                    class:used-card={usedIndex >= 0}
                    type="button"
                    disabled={busy || dead.includes(card) || usedLocked}
                    onclick={() => (usedIndex >= 0 ? removeCard(card) : placeCard(card))}
                    title={dead.includes(card) ? 'Unavailable' : usedLocked ? 'Locked' : usedIndex >= 0 ? 'Remove from hand' : symbol(card)}
                  >
                    {rank}
                  </button>
                {/each}
              </div>
            {/each}
          </div>

          <div class="action-row">
            <button class="primary" type="button" disabled={!filled || busy} onclick={primaryAction}>Continue →</button>
          </div>
        </section>
      {:else if phase === 'result'}
        <section class="panel">
          <div class="section-head">
            <h1>Discard</h1>
          </div>

          <div class="hand-row" aria-label="Discard selection">
            {#each slots as card, index}
              <CardFace
                {card}
                selected={discardSel.has(index)}
                recommended={best?.discard.includes(card)}
                label={`${discardSel.has(index) ? 'Keep' : 'Discard'} ${symbol(card)}`}
                onClick={() => toggleDiscard(index)}
              />
            {/each}
          </div>

          <div class="result">
            <div class="best-line">
              <span>Best</span>
              <MiniCards cards={best.discard} />
              <b>{fmt(best.ev)}</b>
            </div>
            <div class="move-list">
              {#each topMoves as move, index}
                <button
                  class:active={sameSet(move.discard, selectedDiscard)}
                  type="button"
                  onclick={() => pickMove(move)}
                >
                  <span>{index + 1}</span>
                  <MiniCards cards={move.discard} />
                  <b>{fmt(move.ev)}</b>
                </button>
              {/each}
            </div>
          </div>

          <div class="action-row">
            <button class="primary" type="button" disabled={busy} onclick={advance}>Continue →</button>
          </div>
        </section>
      {:else if phase === 'score' && finalScore}
        <section class="panel score-view">
          <div class="section-head">
            <h1>{fmt(finalScore.score)}</h1>
          </div>
          <div class="hand-row" aria-label="Final hand">
            {#each slots as card}
              <CardFace {card} disabled label={symbol(card)} />
            {/each}
          </div>
          <p><b>{finalScore.totalChips}</b> chips x <b>{finalScore.totalMult}</b> mult</p>
        </section>
      {/if}
    </div>
  </main>

  <footer class="footer">
    <p>&copy; {currentYear} <a href="https://dycoke.github.io/" target="_blank" rel="noreferrer">Andy Chen</a></p>
    <p>All code runs locally in your browser. Learn more <a href="https://dycoke.github.io/blog/2026-06-22-dst-balatro-solver/" target="_blank" rel="noreferrer">here</a>.</p>
  </footer>
</div>

{#if busy}
  <div class="overlay" role="status" aria-live="polite">
    <div class="loader">
      <span>{overlayText}</span>
      {#if overlayDeterminate}
        <div class="progress"><div style={`width: ${progress}%`}></div></div>
      {:else}
        <div class="bar"></div>
      {/if}
    </div>
  </div>
{/if}
