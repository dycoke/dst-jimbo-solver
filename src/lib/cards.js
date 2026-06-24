export const SUITS = ['S', 'H', 'C', 'D'];
export const SUIT_SYM = { S: '♠', H: '♥', C: '♣', D: '♦' };
export const RANKS = ['A', '2', '3', '4', '5', '6', '7', '8', '9', '10', 'J', 'Q', 'K'];

export function rankVal(rank) {
  if (rank === 'A') return 1;
  if (rank === 'J') return 11;
  if (rank === 'Q') return 12;
  if (rank === 'K') return 13;
  return Number.parseInt(rank, 10);
}

export function cardIndex(card) {
  const suit = card.slice(-1);
  const rank = card.slice(0, -1);
  return SUITS.indexOf(suit) * 13 + (rankVal(rank) - 1);
}

export function isRedSuit(card) {
  const suit = card.slice(-1);
  return suit === 'H' || suit === 'D';
}

export function popcount(value) {
  let count = 0;
  let v = value;
  while (v) {
    count += v & 1;
    v >>>= 1;
  }
  return count;
}

export function binom(n, k) {
  if (k < 0 || k > n) return 0;
  k = Math.min(k, n - k);
  let result = 1;
  for (let i = 0; i < k; i++) result = (result * (n - i)) / (i + 1);
  return Math.round(result);
}

export function symbol(card) {
  return card.slice(0, -1) + SUIT_SYM[card.slice(-1)];
}

export function fmt(value) {
  return Math.round(value).toLocaleString();
}

export function fmtEv(value) {
  return value.toLocaleString(undefined, {
    minimumFractionDigits: 2,
    maximumFractionDigits: 2,
  });
}
