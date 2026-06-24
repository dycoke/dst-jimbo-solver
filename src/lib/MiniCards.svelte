<script>
  import { isRedSuit, symbol } from './cards.js';

  export let cards = [];
</script>

<span class="mini-cards">
  {#if cards.length === 0}
    <span class="keep-all">Keep all</span>
  {:else}
    {#each cards as card}
      <span class:red={isRedSuit(card)}>{symbol(card)}</span>
    {/each}
  {/if}
</span>

<style>
  .mini-cards {
    display: inline-flex;
    align-items: center;
    gap: 8px;
    min-width: 0;
    color: var(--ink);
    font-family: var(--font-mono);
    font-size: 13px;
    font-weight: 700;
    white-space: nowrap;
  }

  .red {
    color: var(--red);
  }

  .keep-all {
    color: var(--muted);
    font-family: var(--font-ui);
    font-weight: 600;
  }
</style>
