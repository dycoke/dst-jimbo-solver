// Emscripten/Embind wrapper around the DST/JIMBO Balatro solver.
//
// Defining BALATRO_SOLVER_TESTING strips the CLI shell (main, arg parsing and
// the on-disk aggregate-table cache) from balatro_cli.cpp while keeping every
// core solver function. The aggregate table is rebuilt at runtime in the
// browser via buildAggTable() -- no cached tables are compiled into the wasm.
//
// All results are returned as JSON strings to keep the JS<->C++ boundary simple.

#define BALATRO_SOLVER_TESTING
#include "balatro_cli.cpp"

#include <emscripten/bind.h>
#include <memory>
#include <sstream>

namespace {

// ---- Aggregate-table cache (current joker only) ---------------------------
// A full table is ~92 MB. A single game uses one joker, so we keep just the
// table for the joker most recently solved and rebuild when it changes.
std::unique_ptr<AggTable> g_table;
int g_tableJoker = -1;

// Cache of the most recently built dead-card view (one per worker). Round-1
// chunks for the same discard set reuse it instead of rebuilding (~0.2s each).
std::unique_ptr<DeadView> g_dv;
u64 g_dvDead = ~0ULL;

const AggTable& tableFor(Joker joker) {
    if (!g_table || g_tableJoker != (int)joker) {
        g_table = std::make_unique<AggTable>(buildAggTable(FULL_DECK_N, joker, false));
        g_tableJoker = (int)joker;
        g_dv.reset();        // old view points into the old table
        g_dvDead = ~0ULL;
    }
    return *g_table;
}

// ---- Small JSON helpers ----------------------------------------------------
std::string jsonNumber(double v) {
    std::ostringstream oss;
    oss << std::setprecision(12) << v;
    return oss.str();
}

std::string jsonCardArray(u64 mask) {
    auto cards = cardsFromMask(mask);
    std::ostringstream oss;
    oss << '[';
    for (size_t i = 0; i < cards.size(); ++i) {
        if (i) oss << ',';
        oss << '"' << cardToString(cards[i]) << '"';
    }
    oss << ']';
    return oss.str();
}

std::string jsonError(const std::string& msg) {
    std::ostringstream oss;
    oss << "{\"error\":\"";
    for (char c : msg) {
        if (c == '"' || c == '\\') oss << '\\';
        oss << c;
    }
    oss << "\"}";
    return oss.str();
}

std::string handTypeName(int rank) {
    switch (rank) {
        case 1: return "High Card";
        case 2: return "Pair";
        case 3: return "Two Pair";
        case 4: return "Three of a Kind";
        case 5: return "Straight";
        case 6: return "Flush";
        case 7: return "Full House";
        case 8: return "Four of a Kind";
        case 9: return "Straight Flush";
        case 10: return "Royal Flush";
    }
    return "?";
}

}  // namespace

// solveJSON: rank every legal discard for the given round.
// Returns {"round":R,"moves":[{"discard":[...],"keep":[...],"ev":N,"count":N}, ...]}
std::string solveJSON(int jokerInt, int round,
                      std::string handStr, std::string deadStr, std::string prevKeptStr,
                      int chips, int mult, int topN) {
    try {
        Joker joker = static_cast<Joker>(jokerInt);
        u64 hand = parseCardList(handStr);
        u64 dead = deadStr.empty() ? 0ULL : parseCardList(deadStr);
        u64 prevKept = prevKeptStr.empty() ? 0ULL : parseCardList(prevKeptStr);

        if (popcount64(hand) != 5) return jsonError("Hand must contain exactly 5 cards");
        if (hand & dead) return jsonError("Hand and dead cards overlap");

        const AggTable& table = tableFor(joker);

        struct Row { u64 discard, keep; double ev; i64 count; };
        std::vector<Row> rows;

        if (round == 1) {
            auto moves = solveRound1EVAll(table, joker, hand, chips, mult);
            for (const auto& m : moves)
                rows.push_back({m.discard, m.keep, m.ev, m.firstReplacementStates});
        } else {
            auto moves = solveRound2EVAll(table, nullptr, joker, hand, dead, prevKept, chips, mult);
            for (const auto& m : moves)
                rows.push_back({m.discard, m.keep, m.ev, m.outcomes});
        }

        int limit = (topN > 0 && topN < (int)rows.size()) ? topN : (int)rows.size();
        std::ostringstream oss;
        oss << "{\"round\":" << round << ",\"moves\":[";
        for (int i = 0; i < limit; ++i) {
            const Row& r = rows[i];
            if (i) oss << ',';
            oss << "{\"discard\":" << jsonCardArray(r.discard)
                << ",\"keep\":" << jsonCardArray(r.keep)
                << ",\"ev\":" << jsonNumber(r.ev)
                << ",\"count\":" << r.count << '}';
        }
        oss << "]}";
        return oss.str();
    } catch (const std::exception& e) {
        return jsonError(e.what());
    }
}

// applyDiscardJSON: accumulated chips/mult after the player's actual discard.
// Returns {"chips":N,"mult":N}
std::string applyDiscardJSON(int jokerInt, int round,
                             std::string keepStr, std::string discardStr, std::string prevKeptStr,
                             int chips, int mult) {
    try {
        Joker joker = static_cast<Joker>(jokerInt);
        u64 keep = keepStr.empty() ? 0ULL : parseCardList(keepStr);
        u64 discard = discardStr.empty() ? 0ULL : parseCardList(discardStr);
        u64 prevKept = prevKeptStr.empty() ? 0ULL : parseCardList(prevKeptStr);
        auto [c, m] = applyDiscardEffects(joker, keep, discard, prevKept, chips, mult, round);
        std::ostringstream oss;
        oss << "{\"chips\":" << c << ",\"mult\":" << m << '}';
        return oss.str();
    } catch (const std::exception& e) {
        return jsonError(e.what());
    }
}

// scoreFinalJSON: final score for a completed 5-card hand.
// Returns {"baseChips":N,"baseMult":N,"deltaChips":N,"deltaMult":N,"score":N,"handType":"..."}
std::string scoreFinalJSON(int jokerInt, std::string handStr, int chips, int mult) {
    try {
        Joker joker = static_cast<Joker>(jokerInt);
        u64 hand = parseCardList(handStr);
        if (popcount64(hand) != 5) return jsonError("Final hand must contain exactly 5 cards");
        auto cards = fiveCardsFromMask(hand, "final hand");
        ScoreDelta d = finalDeltaFromCards(cards, joker);
        int rank = pokerRankFromCards(cards);
        long long totalChips = (long long)chips + d.chips;
        long long totalMult = (long long)mult + d.mult;
        long long score = totalChips * totalMult;
        std::ostringstream oss;
        oss << "{\"baseChips\":" << chips << ",\"baseMult\":" << mult
            << ",\"deltaChips\":" << d.chips << ",\"deltaMult\":" << d.mult
            << ",\"totalChips\":" << totalChips << ",\"totalMult\":" << totalMult
            << ",\"score\":" << score
            << ",\"handType\":\"" << handTypeName(rank) << "\"}";
        return oss.str();
    } catch (const std::exception& e) {
        return jsonError(e.what());
    }
}

// solveRound1ChunkJSON: evaluate ONE round-1 discard candidate (keepBits) over a
// slice of its possible draws, for parallel solving across Web Workers.
//
// Draws (combinations of `firstDiscardCount` cards from the 47 not in hand) are
// partitioned by the position of their smallest card in the available-card list:
// this chunk handles draws whose smallest card is at position [firstPosStart,
// firstPosEnd). That avoids any index-skipping and lets the JS side balance work.
// Returns {"keepBits":K,"sumEv":<partial sum of round-2 EVs>,"count":N}.
std::string solveRound1ChunkJSON(int jokerInt, std::string handStr, int chips, int mult,
                                 int keepBits, int firstPosStart, int firstPosEnd) {
    try {
        Joker joker = static_cast<Joker>(jokerInt);
        u64 hand = parseCardList(handStr);
        if (popcount64(hand) != 5) return jsonError("Hand must contain exactly 5 cards");

        const AggTable& table = tableFor(joker);
        auto handCards = fiveCardsFromMask(hand, "round 1 hand");
        auto subsets = subsetMasksForHand(handCards);
        u64 keep1 = subsets[keepBits & 31];
        u64 discard1 = hand & ~keep1;
        int d1 = popcount64(discard1);
        auto eff = applyDiscardEffects(joker, keep1, discard1, 0, chips, mult, 1);
        int c1 = eff.first, m1 = eff.second;

        // Materialize a dead-card view for large discards (matches the CLI's
        // default --materialize-dead-from 4); cache it across chunks.
        const DeadView* view = nullptr;
        if (d1 >= 4) {
            if (!g_dv || g_dvDead != discard1) {
                g_dv.reset();   // free the old view before allocating the new one
                g_dv = std::make_unique<DeadView>(table, discard1, false);
                g_dvDead = discard1;
            }
            view = g_dv.get();
        }

        long double sum = 0;
        i64 count = 0;
        auto solveDraw = [&](u64 draw) {
            u64 hand2 = keep1 | draw;
            auto best = solveRound2EVBest(table, view, joker, hand2, discard1, keep1, c1, m1, 5);
            if (best) { sum += best->ev; count++; }
        };

        if (d1 == 0) {
            if (firstPosStart <= 0 && firstPosEnd > 0) solveDraw(0);  // single empty draw
        } else {
            auto cards = cardsFromMask(allDeckMask(table.n) & ~hand);
            int A = (int)cards.size();
            int lastFirst = A - d1;  // smallest card can sit at positions 0..A-d1
            for (int p = firstPosStart; p < firstPosEnd && p <= lastFirst; ++p) {
                u64 base = bitOf(cards[p]);
                std::vector<int> suffix(cards.begin() + p + 1, cards.end());
                auto v2 = [&](u64 mask) { solveDraw(base | mask); };
                forEachMaskFromCards(suffix, d1 - 1, v2);
            }
        }

        std::ostringstream oss;
        oss << "{\"keepBits\":" << (keepBits & 31)
            << ",\"sumEv\":" << std::setprecision(17) << (double)sum
            << ",\"count\":" << count << '}';
        return oss.str();
    } catch (const std::exception& e) {
        return jsonError(e.what());
    }
}

// Current size of this module's WebAssembly linear memory, in bytes.
double wasmHeapBytes() {
    return (double)__builtin_wasm_memory_size(0) * 65536.0;
}

EMSCRIPTEN_BINDINGS(balatro) {
    emscripten::function("solveJSON", &solveJSON);
    emscripten::function("solveRound1ChunkJSON", &solveRound1ChunkJSON);
    emscripten::function("applyDiscardJSON", &applyDiscardJSON);
    emscripten::function("scoreFinalJSON", &scoreFinalJSON);
    emscripten::function("wasmHeapBytes", &wasmHeapBytes);
}
