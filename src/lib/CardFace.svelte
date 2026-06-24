<script>
  import { isRedSuit, SUIT_SYM } from './cards.js';

  export let card = null;
  export let active = false;
  export let locked = false;
  export let selected = false;
  export let recommended = false;
  export let disabled = false;
  export let label = 'Select card slot';
  export let onClick = () => {};

  $: rank = card ? card.slice(0, -1) : '';
  $: suit = card ? card.slice(-1) : '';
  $: red = card ? isRedSuit(card) : false;
</script>

<button
  class:empty={!card}
  class:active
  class:locked
  class:selected
  class:recommended
  class:red
  class="card-face"
  type="button"
  aria-label={label}
  disabled={disabled}
  onclick={onClick}
>
  {#if card}
    <span class="corner">{rank}{SUIT_SYM[suit]}</span>
    <span class="pip">{SUIT_SYM[suit]}</span>
    {#if locked}<span class="status-dot" aria-hidden="true"></span>{/if}
  {:else}
    <span class="slot-mark" aria-hidden="true"></span>
  {/if}
</button>

<style>
  .card-face {
    --card-color: var(--card-ink);
    position: relative;
    width: var(--card-w);
    height: var(--card-h);
    padding: 8px;
    border: 1px solid var(--line-strong);
    border-radius: var(--radius-card);
    background: var(--card-bg);
    color: var(--card-color);
    cursor: pointer;
    font-family: var(--font-mono);
    font-weight: 700;
    box-shadow: var(--card-shadow);
    transition: transform 140ms ease, border-color 120ms ease, box-shadow 140ms ease;
  }

  .card-face::after {
    content: "";
    position: absolute;
    inset: 4px;
    border: 1px solid var(--card-inset);
    border-radius: 0;
    pointer-events: none;
  }

  .card-face.red {
    --card-color: var(--red);
  }

  .corner {
    position: absolute;
    top: 9px;
    left: 9px;
    z-index: 1;
    font-size: 14px;
    line-height: 1;
  }

  .pip {
    position: absolute;
    inset: 0;
    display: grid;
    place-items: center;
    font-size: 30px;
  }

  .empty {
    background: transparent;
    border-style: dashed;
    box-shadow: none;
  }

  .slot-mark {
    position: absolute;
    inset: 50% auto auto 50%;
    width: 18px;
    height: 18px;
    transform: translate(-50%, -50%);
  }

  .slot-mark::before,
  .slot-mark::after {
    content: "";
    position: absolute;
    background: var(--muted);
    border-radius: 0;
  }

  .slot-mark::before {
    top: 50%;
    left: 2px;
    right: 2px;
    height: 2px;
    transform: translateY(-50%);
  }

  .slot-mark::after {
    top: 2px;
    bottom: 2px;
    left: 50%;
    width: 2px;
    transform: translateX(-50%);
  }

  .active {
    border-color: var(--focus);
    box-shadow: 0 0 0 3px var(--focus-soft);
  }

  .locked {
    cursor: default;
  }

  .status-dot {
    position: absolute;
    right: 8px;
    bottom: 8px;
    width: 5px;
    height: 5px;
    border-radius: 0;
    background: var(--muted);
  }

  .recommended {
    border-color: var(--focus);
  }

  .selected {
    border-color: var(--red);
    box-shadow: 0 0 0 3px var(--red-soft), 0 14px 24px rgb(24 26 24 / 14%);
    transform: translateY(-10px);
  }

  .card-face:disabled {
    color: var(--card-color);
    cursor: default;
    opacity: 1;
  }

  @media (hover: hover) {
    .card-face:not(:disabled):hover {
      border-color: var(--focus);
      transform: translateY(-4px);
    }

    .card-face.selected:hover {
      transform: translateY(-10px);
    }
  }
</style>
