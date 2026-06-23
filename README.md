# DST Balatro Solver

A small C++17 command-line solver for the Don't Starve Together JIMBO Balatro minigame.

Given a joker, round, and visible hand, it returns the discard with the highest expected final score.

## Build

```bash
make
```

or:

```bash
cmake -S . -B build
cmake --build build --config Release
```

## Example

```bash
./balatro_cli --joker Wurt --round 2 --hand "QH KC 4C 8D 9S"
```

For round 2 after a previous discard, pass the unavailable cards with `--dead`.

```bash
./balatro_cli --joker WX-78 --round 2 --hand "AH 7H QS 3C 9D" --dead "4C 8D" --prev-kept "AH 7H"
```

## CLI options

| Flag | Description | Default / notes |
| --- | --- | --- |
| `--help`, `-h` | Print usage and exit. | |
| `--joker NAME` | Choose the active joker. | Default: `None`. Enabled: Walter, Wanda, Warly, Wathgrithr, Wickerbottom, Willow, Wilson, Winona, Wolfgang, Woodie, Wormwood, Wortox, Wurt, WX-78, None. Disabled by design: Waxwell, Webber, Wendy, Wes. |
| `--round 1\|2` | Current discard round. | Default: `2`. |
| `--hand "AS KH ..."` | Current 5-card hand. Suits are `S`, `H`, `C`, `D`; ranks are `A`, `2`..`10`, `T`, `J`, `Q`, `K`. | Required by validation; must contain exactly 5 cards. |
| `--objective ev` | Maximize exact expected score using aggregate moments. | Default: `ev`; only `ev` is supported. |
| `--dead "..."` | Cards already discarded in previous rounds. | Empty by default. Needed for round 2 after a previous discard. |
| `--prev-kept "..."` | WX-78 helper: cards in the current hand that were kept last round. | Empty by default. Must be a subset of `--hand`. |
| `--chips N` | Current chips before this discard. | Default: `80` for Wanda, otherwise `0`. |
| `--mult N` | Current mult before this discard. | Default: `0`. |
| `--top N` | Number of candidate moves to print. | Default: `5`; must be positive. |
| `--cache-dir DIR` | Aggregate-table cache directory. | Default: `.balatro_cache`. |
| `--no-cache` | Rebuild aggregate table without loading or saving cache. | Cache is enabled by default. |
| `--verbose` | Print timing details and interactive progress bars to stderr. | Off by default. |
| `--max-first-discard N` | Testing/demo cap for the first discard. | Default: `5`; must be `0`..`5`. |
| `--max-second-discard N` | Testing/demo cap for the second discard. | Default: `5`; must be `0`..`5`. |
| `--materialize-dead-from N` | Build a dead-card aggregate view for round-1 candidates with at least `N` first discards. | Default: `4`. |

The first run for a joker builds an aggregate cache in `.balatro_cache/`; later runs reuse it.
