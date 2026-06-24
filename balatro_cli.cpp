#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

using i64 = long long;
using u64 = unsigned long long;

static constexpr int HAND_SIZE = 5;
static constexpr int FULL_DECK_N = 52;
static constexpr double EPS = 1e-9;

static bool stderrIsTTY() {
#if defined(_WIN32)
    return _isatty(_fileno(stderr)) != 0;
#else
    return isatty(fileno(stderr)) != 0;
#endif
}

struct ProgressBar {
    bool enabled = false;
    bool finished = false;
    std::string label;
    i64 total = 0;
    i64 current = 0;
    i64 lastPainted = -1;
    std::chrono::steady_clock::time_point lastPaint = std::chrono::steady_clock::now();

    ProgressBar() = default;
    ProgressBar(std::string label_, i64 total_, bool verbose)
        : enabled(verbose && total_ > 0 && stderrIsTTY()),
          label(std::move(label_)),
          total(std::max<i64>(1, total_)) {
        if (enabled) paint();
    }

    ~ProgressBar() {
        finish();
    }

    void increment(i64 delta = 1) {
        update(current + delta);
    }

    void update(i64 value, bool force = false) {
        if (!enabled || finished) return;
        current = std::min(total, std::max<i64>(0, value));
        auto now = std::chrono::steady_clock::now();
        if (!force && current < total &&
            std::chrono::duration_cast<std::chrono::milliseconds>(now - lastPaint).count() < 80) {
            return;
        }
        paint();
    }

    void finish() {
        if (!enabled || finished) return;
        current = total;
        if (lastPainted != current) paint();
        std::fprintf(stderr, "\n");
        std::fflush(stderr);
        finished = true;
    }

private:
    void paint() {
        static constexpr int width = 28;
        std::string shown = label;
        if (shown.size() > 24) shown = shown.substr(0, 21) + "...";
        double ratio = total ? (double)current / (double)total : 1.0;
        ratio = std::min(1.0, std::max(0.0, ratio));
        int filled = (int)std::round(ratio * width);
        if (filled > width) filled = width;

        std::fprintf(stderr, "\r%-24s [", shown.c_str());
        for (int i = 0; i < width; ++i) {
            std::fputc(i < filled ? '#' : '-', stderr);
        }
        std::fprintf(stderr, "] %6.2f%% %lld/%lld",
                     ratio * 100.0,
                     (long long)current,
                     (long long)total);
        std::fflush(stderr);
        lastPainted = current;
        lastPaint = std::chrono::steady_clock::now();
    }
};

struct Agg {
    i64 count = 0;
    i64 sum_dc = 0;
    i64 sum_dm = 0;
    i64 sum_dc_dm = 0;

    Agg& operator+=(const Agg& o) {
        count += o.count;
        sum_dc += o.sum_dc;
        sum_dm += o.sum_dm;
        sum_dc_dm += o.sum_dc_dm;
        return *this;
    }
    Agg& operator-=(const Agg& o) {
        count -= o.count;
        sum_dc -= o.sum_dc;
        sum_dm -= o.sum_dm;
        sum_dc_dm -= o.sum_dc_dm;
        return *this;
    }
};

struct ScoreDelta {
    int chips = 0;
    int mult = 0;
};

enum class Joker {
    None,
    Walter,
    Wanda,
    Warly,
    Wathgrithr,
    Wickerbottom,
    Willow,
    Wilson,
    Winona,
    Wolfgang,
    Woodie,
    Wormwood,
    Wortox,
    Wurt,
    WX78,
};

#ifndef BALATRO_SOLVER_TESTING
static std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower((unsigned char)c));
    return s;
}

static Joker parseJoker(const std::string& raw) {
    std::string s = lower(raw);
    if (s == "none") return Joker::None;
    if (s == "walter") return Joker::Walter;
    if (s == "wanda") return Joker::Wanda;
    if (s == "warly") return Joker::Warly;
    if (s == "wathgrithr" || s == "wigfrid" || s == "wigfrith") return Joker::Wathgrithr;
    if (s == "wickerbottom") return Joker::Wickerbottom;
    if (s == "willow") return Joker::Willow;
    if (s == "wilson") return Joker::Wilson;
    if (s == "winona") return Joker::Winona;
    if (s == "wolfgang") return Joker::Wolfgang;
    if (s == "woodie") return Joker::Woodie;
    if (s == "wormwood") return Joker::Wormwood;
    if (s == "wortox") return Joker::Wortox;
    if (s == "wurt") return Joker::Wurt;
    if (s == "wx78" || s == "wx-78" || s == "wx_78") return Joker::WX78;
    throw std::runtime_error("Unknown joker: " + raw);
}
#endif

static std::string jokerName(Joker j) {
    switch (j) {
        case Joker::None: return "None";
        case Joker::Walter: return "Walter";
        case Joker::Wanda: return "Wanda";
        case Joker::Warly: return "Warly";
        case Joker::Wathgrithr: return "Wathgrithr";
        case Joker::Wickerbottom: return "Wickerbottom";
        case Joker::Willow: return "Willow";
        case Joker::Wilson: return "Wilson";
        case Joker::Winona: return "Winona";
        case Joker::Wolfgang: return "Wolfgang";
        case Joker::Woodie: return "Woodie";
        case Joker::Wormwood: return "Wormwood";
        case Joker::Wortox: return "Wortox";
        case Joker::Wurt: return "Wurt";
        case Joker::WX78: return "WX-78";
    }
    return "?";
}

static int rankOf(int card) { return (card % 13) + 1; }  // A=1, J=11, Q=12, K=13
static int suitOf(int card) { return card / 13; }         // 0=S, 1=H, 2=C, 3=D
static u64 bitOf(int card) { return 1ULL << card; }

static int cardChipValue(int card) {
    int r = rankOf(card);
    if (r == 1) return 11;
    return r;
}

static bool isFace(int card) {
    int r = rankOf(card);
    return r == 11 || r == 12 || r == 13;
}

static bool isHeart(int card) { return suitOf(card) == 1; }
static bool isClub(int card) { return suitOf(card) == 2; }
static int popcount64(u64 x) { return __builtin_popcountll(x); }

template <typename Fn>
static void forEachCardInMask(u64 mask, Fn& fn) {
    while (mask) {
        int c = __builtin_ctzll(mask);
        fn(c);
        mask &= mask - 1;
    }
}

static std::vector<int> cardsFromMask(u64 mask) {
    std::vector<int> out;
    while (mask) {
        int c = __builtin_ctzll(mask);
        out.push_back(c);
        mask &= mask - 1;
    }
    return out;
}

static bool fillFiveCardsFromMask(u64 mask, std::array<int,5>& out) {
    int i = 0;
    while (mask) {
        if (i == HAND_SIZE) return false;
        int c = __builtin_ctzll(mask);
        out[i++] = c;
        mask &= mask - 1;
    }
    return i == HAND_SIZE;
}

static std::array<int,5> fiveCardsFromMask(u64 mask, const char* context) {
    std::array<int,5> out{};
    if (!fillFiveCardsFromMask(mask, out)) {
        throw std::runtime_error(std::string(context) + " must contain 5 cards");
    }
    return out;
}

static std::string cardToString(int card) {
    static const char* suits = "SHCD";
    int r = rankOf(card);
    std::string rs;
    if (r == 1) rs = "A";
    else if (r == 10) rs = "10";
    else if (r == 11) rs = "J";
    else if (r == 12) rs = "Q";
    else if (r == 13) rs = "K";
    else rs = std::to_string(r);
    rs.push_back(suits[suitOf(card)]);
    return rs;
}

static std::string maskToString(u64 mask) {
    auto v = cardsFromMask(mask);
    if (v.empty()) return "(none)";
    std::ostringstream oss;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) oss << ' ';
        oss << cardToString(v[i]);
    }
    return oss.str();
}

static int parseCardToken(std::string tok) {
    if (tok.empty()) throw std::runtime_error("Empty card token");
    for (char& c : tok) c = char(std::toupper((unsigned char)c));
    char s = tok.back();
    int suit = -1;
    if (s == 'S') suit = 0;
    else if (s == 'H') suit = 1;
    else if (s == 'C') suit = 2;
    else if (s == 'D') suit = 3;
    else throw std::runtime_error("Bad suit in card token: " + tok);

    std::string rstr = tok.substr(0, tok.size() - 1);
    int r = -1;
    if (rstr == "A") r = 1;
    else if (rstr == "T" || rstr == "10") r = 10;
    else if (rstr == "J") r = 11;
    else if (rstr == "Q") r = 12;
    else if (rstr == "K") r = 13;
    else {
        try { r = std::stoi(rstr); } catch (...) { r = -1; }
    }
    if (r < 1 || r > 13) throw std::runtime_error("Bad rank in card token: " + tok);
    return suit * 13 + (r - 1);
}

static u64 parseCardList(const std::string& text) {
    std::istringstream iss(text);
    std::string tok;
    u64 mask = 0;
    while (iss >> tok) {
        int c = parseCardToken(tok);
        if (mask & bitOf(c)) throw std::runtime_error("Duplicate card: " + tok);
        mask |= bitOf(c);
    }
    return mask;
}

static u64 allDeckMask(int n) {
    if (n == 64) return ~0ULL;
    return (1ULL << n) - 1ULL;
}

// Poker-hand multiplier/rank: 1 high card ... 10 royal flush.
static int pokerRankFromCards(const std::array<int,5>& cards) {
    std::array<int, 14> cnt{};
    std::array<int, 5> ranks{};
    int rankCount = 0;
    bool flush = true;
    int s0 = suitOf(cards[0]);
    for (int c : cards) {
        int r = rankOf(c);
        cnt[r]++;
        if (suitOf(c) != s0) flush = false;
    }
    for (int r = 1; r <= 13; ++r) if (cnt[r]) ranks[rankCount++] = r;
    bool unique = rankCount == 5;
    bool wheelOrNormal = false;
    bool broadway = false;
    if (unique) {
        std::sort(ranks.begin(), ranks.begin() + rankCount);
        wheelOrNormal = (ranks[rankCount - 1] - ranks[0] == 4);
        broadway = (ranks[0] == 1 && ranks[1] == 10 && ranks[2] == 11 &&
                    ranks[3] == 12 && ranks[4] == 13);
    }
    bool straight = unique && (wheelOrNormal || broadway);
    bool royal = flush && broadway;

    int pairs = 0;
    bool three = false, four = false;
    for (int r = 1; r <= 13; ++r) {
        if (cnt[r] == 4) four = true;
        if (cnt[r] == 3) three = true;
        if (cnt[r] == 2) pairs++;
    }

    if (royal) return 10;
    if (straight && flush) return 9;
    if (four) return 8;
    if (three && pairs == 1) return 7;
    if (flush) return 6;
    if (straight) return 5;
    if (three) return 4;
    if (pairs == 2) return 3;
    if (pairs == 1) return 2;
    return 1;
}

[[maybe_unused]] static int pokerRank(u64 handMask) {
    return pokerRankFromCards(fiveCardsFromMask(handMask, "pokerRank hand"));
}

static ScoreDelta finalDeltaFromCards(const std::array<int,5>& cards, Joker joker) {
    ScoreDelta d;
    std::array<int, 4> suitCnt{};
    std::array<int, 14> rankCnt{};
    for (int c : cards) {
        d.chips += cardChipValue(c);
        suitCnt[suitOf(c)]++;
        rankCnt[rankOf(c)]++;
    }

    switch (joker) {
        case Joker::Warly: {
            bool allFour = true;
            for (int s = 0; s < 4; ++s) allFour = allFour && suitCnt[s] > 0;
            if (allFour) d.mult += 4;
            break;
        }
        case Joker::Wathgrithr:
            d.chips += 25 * suitCnt[0];
            break;
        case Joker::Wickerbottom:
            d.mult += rankCnt[12];
            break;
        case Joker::Wilson: {
            int pairs = 0;
            for (int r = 1; r <= 13; ++r) pairs += rankCnt[r] / 2;
            d.mult += 3 * pairs;
            break;
        }
        case Joker::Wolfgang:
            d.chips += 25 * rankCnt[13];
            break;
        case Joker::Wortox:
            d.chips -= 11 * suitCnt[1];
            d.mult += suitCnt[1];
            break;
        default:
            break;
    }

    d.mult += pokerRankFromCards(cards);
    return d;
}

[[maybe_unused]] static ScoreDelta finalDelta(u64 finalHand, Joker joker) {
    return finalDeltaFromCards(fiveCardsFromMask(finalHand, "final hand"), joker);
}

// Aggregate for the unique five-card hand equal to `mask`. Only one final hand
// contains all five of those cards (itself), so this is just w(hand) with
// count 1. We compute it on demand instead of storing C(52,5) such entries,
// which is ~90% of the table's memory.
static Agg aggForFullHand(u64 mask, Joker joker) {
    ScoreDelta d = finalDeltaFromCards(fiveCardsFromMask(mask, "full hand"), joker);
    Agg a;
    a.count = 1;
    a.sum_dc = d.chips;
    a.sum_dm = d.mult;
    a.sum_dc_dm = (i64)d.chips * (i64)d.mult;
    return a;
}

static std::pair<int,int> applyDiscardEffects(Joker joker, u64 kept, u64 discarded,
                                              u64 prevKeptMask,
                                              int chips, int mult,
                                              int roundIndex) {
    switch (joker) {
        case Joker::Walter: {
            std::array<bool, 4> seen{};
            auto visit = [&](int c) { seen[suitOf(c)] = true; };
            forEachCardInMask(discarded, visit);
            int n = 0;
            for (bool b : seen) if (b) n++;
            chips += 15 * n;
            break;
        }
        case Joker::Wanda:
            chips -= 15 * popcount64(discarded);
            break;
        case Joker::Willow:
            {
                auto visit = [&](int c) { if (isFace(c)) chips += 20; };
                forEachCardInMask(discarded, visit);
            }
            break;
        case Joker::Woodie:
            chips += 7 * popcount64(discarded);
            break;
        case Joker::Wormwood:
            {
                auto visit = [&](int c) { if (isClub(c)) chips += 15; };
                forEachCardInMask(kept, visit);
            }
            break;
        case Joker::Wortox:
            {
                auto visit = [&](int c) { if (isHeart(c)) chips += 15; };
                forEachCardInMask(discarded, visit);
            }
            break;
        case Joker::Wurt: {
            int n = 0;
            auto visit = [&](int c) { if (isFace(c)) n++; };
            forEachCardInMask(kept, visit);
            chips += 10 * n * n;
            break;
        }
        case Joker::Winona:
            {
                auto visit = [&](int c) { if (isHeart(c)) mult += 1; };
                forEachCardInMask(kept, visit);
            }
            break;
        case Joker::WX78:
            if (roundIndex == 2) {
                auto visit = [&](int c) {
                    if ((prevKeptMask & bitOf(c)) && isHeart(c)) mult += 2;
                };
                forEachCardInMask(discarded, visit);
            }
            break;
        default:
            break;
    }
    return {chips, mult};
}

struct CombIndexer {
    int n = FULL_DECK_N;
    std::array<std::array<i64, 6>, 65> C{};
    std::array<i64, 6> offset{};
    i64 total = 0;

    explicit CombIndexer(int n_ = FULL_DECK_N) : n(n_) {
        for (int i = 0; i <= 64; ++i) {
            C[i].fill(0);
            C[i][0] = 1;
            for (int k = 1; k <= 5; ++k) {
                if (k > i) C[i][k] = 0;
                else if (k == i) C[i][k] = 1;
                else C[i][k] = C[i-1][k-1] + C[i-1][k];
            }
        }
        total = 0;
        for (int k = 0; k <= 5; ++k) {
            offset[k] = total;
            total += C[n][k];
        }
    }

    i64 choose(int nn, int kk) const {
        if (kk < 0 || kk > 5 || nn < 0 || nn > 64 || kk > nn) return 0;
        return C[nn][kk];
    }

    i64 index(u64 mask) const {
        int k = popcount64(mask);
        if (k < 0 || k > 5) return -1;
        i64 rank = 0;
        int j = 1;
        u64 x = mask;
        while (x) {
            int c = __builtin_ctzll(x);
            if (c >= n) return -1;
            rank += C[c][j];
            j++;
            x &= x - 1;
        }
        return offset[k] + rank;
    }
};

struct AggTable {
    int n = FULL_DECK_N;
    Joker joker = Joker::None;
    CombIndexer idx;
    std::vector<Agg> data;

    AggTable() : idx(FULL_DECK_N) {}
    // Store only subsets of size 0..4 (offset[5] entries); size-5 is computed.
    AggTable(int n_, Joker j) : n(n_), joker(j), idx(n_), data((size_t)idx.offset[5]) {}

    Agg get(u64 mask) const {
        if (popcount64(mask) == 5) return aggForFullHand(mask, joker);
        i64 id = idx.index(mask);
        if (id < 0 || id >= (i64)data.size()) return Agg{};
        return data[(size_t)id];
    }
    Agg& at(u64 mask) {
        i64 id = idx.index(mask);
        if (id < 0 || id >= (i64)data.size()) throw std::runtime_error("bad aggregate index");
        return data[(size_t)id];
    }
};

static void addFinalHandToAgg(AggTable& table, const std::array<int,5>& c) {
    ScoreDelta d = finalDeltaFromCards(c, table.joker);
    Agg one;
    one.count = 1;
    one.sum_dc = d.chips;
    one.sum_dm = d.mult;
    one.sum_dc_dm = (i64)d.chips * (i64)d.mult;

    // Skip m == 31 (the full five-card subset); aggForFullHand handles it.
    std::array<u64, 32> subsets{};
    for (int m = 0; m < 31; ++m) {
        if (m) {
            int b = __builtin_ctz(m);
            subsets[m] = subsets[m & (m - 1)] | bitOf(c[b]);
        }
        i64 id = table.idx.index(subsets[m]);
        table.data[(size_t)id] += one;
    }
}

static AggTable buildAggTable(int n, Joker joker, bool verbose = false) {
    AggTable table(n, joker);
    auto t0 = std::chrono::steady_clock::now();
    i64 hands = 0;
    ProgressBar progress("Aggregate table", table.idx.choose(n, 5), verbose);
    std::array<int,5> c{};
    for (c[0] = 0; c[0] < n - 4; ++c[0])
    for (c[1] = c[0] + 1; c[1] < n - 3; ++c[1])
    for (c[2] = c[1] + 1; c[2] < n - 2; ++c[2])
    for (c[3] = c[2] + 1; c[3] < n - 1; ++c[3])
    for (c[4] = c[3] + 1; c[4] < n; ++c[4]) {
        addFinalHandToAgg(table, c);
        hands++;
        progress.increment();
    }
    
    progress.finish();
    if (verbose) {
        auto t1 = std::chrono::steady_clock::now();
        double sec = std::chrono::duration<double>(t1 - t0).count();
        std::cerr << "Built aggregate table for " << jokerName(joker)
                  << " over C(" << n << ",5)=" << hands
                  << " final hands in " << std::fixed << std::setprecision(3)
                  << sec << "s; entries=" << table.data.size() << "\n";
    }
    return table;
}

#ifndef BALATRO_SOLVER_TESTING
static std::string cacheFileName(const std::string& dir, int n, Joker joker) {
    std::filesystem::create_directories(dir);
    std::string j = lower(jokerName(joker));
    for (char& c : j) if (!std::isalnum((unsigned char)c)) c = '_';
    return dir + "/agg_n" + std::to_string(n) + "_" + j + ".bin";
}

static bool saveAggTable(const AggTable& table, const std::string& path) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    char magic[8] = {'B','A','L','A','G','G','1','\0'};
    int n = table.n;
    int joker = (int)table.joker;
    i64 sz = (i64)table.data.size();
    out.write(magic, sizeof(magic));
    out.write(reinterpret_cast<const char*>(&n), sizeof(n));
    out.write(reinterpret_cast<const char*>(&joker), sizeof(joker));
    out.write(reinterpret_cast<const char*>(&sz), sizeof(sz));
    out.write(reinterpret_cast<const char*>(table.data.data()), sizeof(Agg) * table.data.size());
    return (bool)out;
}

static std::optional<AggTable> loadAggTable(const std::string& path, int expectedN, Joker expectedJoker) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    char magic[8]{};
    int n = 0, joker = 0;
    i64 sz = 0;
    in.read(magic, sizeof(magic));
    in.read(reinterpret_cast<char*>(&n), sizeof(n));
    in.read(reinterpret_cast<char*>(&joker), sizeof(joker));
    in.read(reinterpret_cast<char*>(&sz), sizeof(sz));
    if (std::string(magic, magic + 7) != "BALAGG1") return std::nullopt;
    if (n != expectedN || joker != (int)expectedJoker) return std::nullopt;
    AggTable table(n, expectedJoker);
    if (sz != (i64)table.data.size()) return std::nullopt;
    in.read(reinterpret_cast<char*>(table.data.data()), sizeof(Agg) * table.data.size());
    if (!in) return std::nullopt;
    return table;
}

static AggTable getAggTable(int n, Joker joker, const std::string& cacheDir, bool useCache, bool verbose) {
    if (useCache) {
        std::string path = cacheFileName(cacheDir, n, joker);
        auto loaded = loadAggTable(path, n, joker);
        if (loaded) {
            if (verbose) std::cerr << "Loaded aggregate table from " << path << "\n";
            return std::move(*loaded);
        }
        AggTable built = buildAggTable(n, joker, verbose);
        if (saveAggTable(built, path) && verbose) {
            std::cerr << "Saved aggregate table to " << path << "\n";
        }
        return built;
    }
    return buildAggTable(n, joker, verbose);
}
#endif

template <typename Fn>
static void forEachMaskFromCardsRec(const std::vector<int>& cards, int idx, int left, u64 cur, Fn& fn) {
    if (left == 0) {
        fn(cur);
        return;
    }
    if ((int)cards.size() - idx < left) return;
    for (int i = idx; i <= (int)cards.size() - left; ++i) {
        forEachMaskFromCardsRec(cards, i + 1, left - 1, cur | bitOf(cards[i]), fn);
    }
}

template <typename Fn>
static void forEachMaskFromCards(const std::vector<int>& cards, int k, Fn& fn) {
    if (k < 0 || k > (int)cards.size()) return;
    forEachMaskFromCardsRec(cards, 0, k, 0, fn);
}

template <typename Fn>
static void forEachDrawMaskFromAvailable(u64 available, int k, Fn& fn) {
    auto cards = cardsFromMask(available);
    forEachMaskFromCards(cards, k, fn);
}

static i64 countMasksFromCards(const std::vector<int>& cards, int k, const CombIndexer& idx) {
    return idx.choose((int)cards.size(), k);
}

static Agg getWithoutDeadOnFly(const AggTable& table, u64 subset, u64 dead) {
    if (subset & dead) return Agg{};
    Agg out;
    u64 y = dead;
    // Iterate all submasks of dead.
    for (u64 sub = y;; sub = (sub - 1) & y) {
        u64 q = subset | sub;
        if (popcount64(q) <= 5) {
            Agg a = table.get(q);
            if (popcount64(sub) % 2 == 0) out += a;
            else out -= a;
        }
        if (sub == 0) break;
    }
    return out;
}

struct DeadView {
    u64 dead = 0;
    const AggTable* base = nullptr;
    std::vector<Agg> data;

    DeadView() = default;
    DeadView(const AggTable& table, u64 deadMask, bool verbose = false) : dead(deadMask), base(&table), data(table.data.size()) {
        auto t0 = std::chrono::steady_clock::now();
        int n = table.n;
        auto cards = cardsFromMask(allDeckMask(n) & ~dead);
        // Only size 0..4 are stored; size-5 is computed in get().
        i64 totalMasks = 0;
        for (int k = 0; k <= 4; ++k) totalMasks += countMasksFromCards(cards, k, table.idx);
        ProgressBar progress("Dead-card view", totalMasks, verbose);
        for (int k = 0; k <= 4; ++k) {
            auto visit = [&](u64 s) {
                i64 id = table.idx.index(s);
                data[(size_t)id] = getWithoutDeadOnFly(table, s, dead);
                progress.increment();
            };
            forEachMaskFromCards(cards, k, visit);
        }
        progress.finish();
        if (verbose) {
            auto t1 = std::chrono::steady_clock::now();
            double sec = std::chrono::duration<double>(t1 - t0).count();
            std::cerr << "Materialized dead-card view for dead={" << maskToString(dead)
                      << "} in " << std::fixed << std::setprecision(3) << sec << "s\n";
        }
    }

    Agg get(u64 subset) const {
        if (subset & dead) return Agg{};
        // A_D(S) for |S|=5 is just w(S) (only the hand itself contains all five).
        if (popcount64(subset) == 5) return aggForFullHand(subset, base->joker);
        i64 id = base->idx.index(subset);
        if (id < 0 || id >= (i64)data.size()) return Agg{};
        return data[(size_t)id];
    }
};

static Agg getWithoutDead(const AggTable& table, const DeadView* view, u64 subset, u64 dead) {
    if (view) return view->get(subset);
    return getWithoutDeadOnFly(table, subset, dead);
}

static double evFromAgg(const Agg& a, int baseChips, int baseMult) {
    if (a.count == 0) return -std::numeric_limits<double>::infinity();
    long double total = 0;
    total += (long double)baseChips * (long double)baseMult * (long double)a.count;
    total += (long double)baseChips * (long double)a.sum_dm;
    total += (long double)baseMult * (long double)a.sum_dc;
    total += (long double)a.sum_dc_dm;
    return (double)(total / (long double)a.count);
}

static std::array<u64, 32> subsetMasksForHand(const std::array<int,5>& hand) {
    std::array<u64, 32> subsets{};
    for (int s = 1; s < 32; ++s) {
        int bit = __builtin_ctz(s);
        subsets[s] = subsets[s & (s - 1)] | bitOf(hand[bit]);
    }
    return subsets;
}

static std::array<Agg, 32> exactAggsForSubsets(const AggTable& table,
                                               const DeadView* view,
                                               const std::array<u64,32>& subsets,
                                               u64 dead) {
    std::array<Agg, 32> f{};
    for (int s = 0; s < 32; ++s) {
        f[s] = getWithoutDead(table, view, subsets[s], dead);
    }
    // Mobius inversion: aggregate for final hands whose intersection with current hand is exactly subset s.
    for (int bit = 0; bit < 5; ++bit) {
        for (int s = 0; s < 32; ++s) {
            if ((s & (1 << bit)) == 0) {
                f[s] -= f[s | (1 << bit)];
            }
        }
    }
    return f;
}

[[maybe_unused]] static std::array<Agg, 32> exactAggsForHand(const AggTable& table,
                                                             const DeadView* view,
                                                             const std::array<int,5>& hand,
                                                             u64 dead) {
    auto subsets = subsetMasksForHand(hand);
    return exactAggsForSubsets(table, view, subsets, dead);
}

struct MoveEval {
    u64 discard = 0;
    u64 keep = 0;
    double ev = -std::numeric_limits<double>::infinity();
    i64 outcomes = 0;
};

static bool betterEV(const MoveEval& a, const MoveEval& b) {
    if (a.ev != b.ev) return a.ev > b.ev;
    // Tie-breaker: discard fewer cards, then lexical mask.
    int pa = popcount64(a.discard), pb = popcount64(b.discard);
    if (pa != pb) return pa < pb;
    return a.discard < b.discard;
}

[[maybe_unused]] static std::vector<u64> chooseDrawMasksFromAvailable(u64 available, int k) {
    std::vector<u64> out;
    auto visit = [&](u64 mask) {
        out.push_back(mask);
    };
    forEachDrawMaskFromAvailable(available, k, visit);
    return out;
}

static std::vector<MoveEval> solveRound2EVAll(const AggTable& table, const DeadView* view,
                                              Joker joker, u64 handMask, u64 dead,
                                              u64 prevKeptMask,
                                              int chips, int mult,
                                              int maxDiscardCards = 5) {
    auto hand = fiveCardsFromMask(handMask, "Round 2 hand");
    auto subsets = subsetMasksForHand(hand);

    auto exact = exactAggsForSubsets(table, view, subsets, dead);
    std::vector<MoveEval> results;
    results.reserve(32);
    for (int keepBits = 0; keepBits < 32; ++keepBits) {
        u64 keep = subsets[keepBits];
        u64 discard = handMask & ~keep;
        if (popcount64(discard) > maxDiscardCards) continue;
        auto [c2, m2] = applyDiscardEffects(joker, keep, discard, prevKeptMask, chips, mult, 2);
        double ev = evFromAgg(exact[keepBits], c2, m2);
        MoveEval me;
        me.discard = discard;
        me.keep = keep;
        me.ev = ev;
        me.outcomes = exact[keepBits].count;
        results.push_back(me);
    }
    std::sort(results.begin(), results.end(), betterEV);
    return results;
}

static std::optional<MoveEval> solveRound2EVBest(const AggTable& table, const DeadView* view,
                                                 Joker joker, u64 handMask, u64 dead,
                                                 u64 prevKeptMask,
                                                 int chips, int mult,
                                                 int maxDiscardCards = 5) {
    auto hand = fiveCardsFromMask(handMask, "Round 2 hand");
    auto subsets = subsetMasksForHand(hand);
    auto exact = exactAggsForSubsets(table, view, subsets, dead);

    MoveEval best;
    bool any = false;
    for (int keepBits = 0; keepBits < 32; ++keepBits) {
        u64 keep = subsets[keepBits];
        u64 discard = handMask & ~keep;
        if (popcount64(discard) > maxDiscardCards) continue;
        auto [c2, m2] = applyDiscardEffects(joker, keep, discard, prevKeptMask, chips, mult, 2);
        MoveEval me;
        me.discard = discard;
        me.keep = keep;
        me.ev = evFromAgg(exact[keepBits], c2, m2);
        me.outcomes = exact[keepBits].count;
        if (!any || betterEV(me, best)) {
            best = me;
            any = true;
        }
    }
    if (!any) return std::nullopt;
    return best;
}

struct Round1Result {
    u64 discard = 0;
    u64 keep = 0;
    double ev = -std::numeric_limits<double>::infinity();
    i64 firstReplacementStates = 0;
};

static std::vector<Round1Result> solveRound1EVAll(const AggTable& table,
                                                  Joker joker,
                                                  u64 initialHand,
                                                  int chips,
                                                  int mult,
                                                  int maxFirstDiscardCards = 5,
                                                  int maxSecondDiscardCards = 5,
                                                  int materializeDeadFrom = 4,
                                                  bool verbose = false) {
    auto hand = fiveCardsFromMask(initialHand, "Round 1 hand");
    auto initialSubsets = subsetMasksForHand(hand);
    u64 full = allDeckMask(table.n);
    u64 available0 = full & ~initialHand;
    auto drawCards = cardsFromMask(available0);
    std::vector<Round1Result> results;
    results.reserve(32);

    for (int keepBits = 0; keepBits < 32; ++keepBits) {
        u64 keep1 = initialSubsets[keepBits];
        u64 discard1 = initialHand & ~keep1;
        int d1 = popcount64(discard1);
        if (d1 > maxFirstDiscardCards) continue;

        auto firstEffects = applyDiscardEffects(joker, keep1, discard1, 0, chips, mult, 1);
        int c1 = firstEffects.first;
        int m1 = firstEffects.second;
        std::unique_ptr<DeadView> view;
        if (d1 >= materializeDeadFrom) {
            view = std::make_unique<DeadView>(table, discard1, verbose);
        }

        long double total = 0;
        i64 states = 0;
        ProgressBar progress("Round 1 states", countMasksFromCards(drawCards, d1, table.idx), verbose);
        auto visit = [&](u64 draw) {
            u64 hand2 = keep1 | draw;
            auto second = solveRound2EVBest(table, view.get(), joker, hand2, discard1, keep1, c1, m1, maxSecondDiscardCards);
            if (second) {
                total += second->ev;
                states++;
            }
            progress.increment();
        };
        forEachMaskFromCards(drawCards, d1, visit);
        progress.finish();
        Round1Result rr;
        rr.discard = discard1;
        rr.keep = keep1;
        rr.firstReplacementStates = states;
        rr.ev = states ? (double)(total / (long double)states) : -std::numeric_limits<double>::infinity();
        results.push_back(rr);
        if (verbose) {
            std::cerr << "Round1 candidate discard={" << maskToString(discard1) << "}: states="
                      << states << " EV=" << std::fixed << std::setprecision(4) << rr.ev << "\n";
        }
    }
    std::sort(results.begin(), results.end(), [](const Round1Result& a, const Round1Result& b) {
        if (std::abs(a.ev - b.ev) > EPS) return a.ev > b.ev;
        int pa = popcount64(a.discard), pb = popcount64(b.discard);
        if (pa != pb) return pa < pb;
        return a.discard < b.discard;
    });
    return results;
}

#ifndef BALATRO_SOLVER_TESTING
struct Options {
    bool verbose = false;
    bool useCache = true;
    std::string cacheDir = ".balatro_cache";
    int round = 2;
    Joker joker = Joker::None;
    std::string objective = "ev";
    u64 hand = 0;
    u64 dead = 0;
    u64 prevKept = 0;
    int chips = std::numeric_limits<int>::min();
    int mult = 0;
    int top = 5;
    int maxFirstDiscard = 5;
    int maxSecondDiscard = 5;
    int materializeDeadFrom = 4;
};

static void printHelp(const char* argv0) {
    std::cout <<
R"HELP(Balatro/DST mini-game solver demo

Usage:
  )HELP" << argv0 << R"HELP( --joker Wurt --round 2 --hand "QH KC 4C 8D 9S" --objective ev
  )HELP" << argv0 << R"HELP( --joker Woodie --round 1 --hand "AS KH QC 8D 3C" --objective ev

Options:
  --joker NAME              Enabled: Walter, Wanda, Warly, Wathgrithr, Wickerbottom,
                            Willow, Wilson, Winona, Wolfgang, Woodie, Wormwood,
                            Wortox, Wurt, WX-78, None.
                            Disabled by design: Waxwell, Webber, Wendy, Wes.
  --round 1|2               Current discard round. Default: 2.
  --hand "AS KH ..."        Current 5-card hand. Suits: S,H,C,D. Ranks: A,2..10,T,J,Q,K.
  --objective ev            Maximize exact expected score using aggregate moments.
  --dead "..."              Cards already discarded in previous rounds. Needed for round 2.
  --prev-kept "..."         WX-78 helper: cards in current hand that were kept last round.
  --chips N                 Current chips before this discard. Default: 80 for Wanda, else 0.
  --mult N                  Current mult before this discard. Default: 0.
  --top N                   Number of candidate moves to print. Default: 5.
  --cache-dir DIR           Aggregate-table cache directory. Default: .balatro_cache.
  --no-cache                Rebuild aggregate table without loading/saving cache.
  --verbose                 Print timing details and interactive progress bars to stderr.
  --max-first-discard N     Testing/demo cap. Default: 5.
  --max-second-discard N    Testing/demo cap. Default: 5.
  --materialize-dead-from N Build a dead-card aggregate view for round-1 candidates with at
                            least N first discards. Default: 4.
Examples:
  )HELP" << argv0 << R"HELP( --joker Wurt --round 2 --hand "QH KC 4C 8D 9S" --objective ev
  )HELP" << argv0 << R"HELP( --joker WX-78 --round 2 --hand "AH 7H QS 3C 9D" --dead "4C 8D" --prev-kept "AH 7H" --objective ev
  )HELP" << argv0 << R"HELP( --joker Woodie --round 1 --hand "AS KH QC 8D 3C" --objective ev --verbose
)HELP";
}

static Options parseArgs(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const std::string& name) -> std::string {
            if (i + 1 >= argc) throw std::runtime_error("Missing value after " + name);
            return argv[++i];
        };
        if (a == "--help" || a == "-h") { printHelp(argv[0]); std::exit(0); }
        else if (a == "--verbose") opt.verbose = true;
        else if (a == "--no-cache") opt.useCache = false;
        else if (a == "--joker") opt.joker = parseJoker(need(a));
        else if (a == "--round") opt.round = std::stoi(need(a));
        else if (a == "--hand") opt.hand = parseCardList(need(a));
        else if (a == "--dead") opt.dead = parseCardList(need(a));
        else if (a == "--prev-kept") opt.prevKept = parseCardList(need(a));
        else if (a == "--objective") opt.objective = lower(need(a));
        else if (a == "--chips") opt.chips = std::stoi(need(a));
        else if (a == "--mult") opt.mult = std::stoi(need(a));
        else if (a == "--top") opt.top = std::stoi(need(a));
        else if (a == "--cache-dir") opt.cacheDir = need(a);
        else if (a == "--max-first-discard") opt.maxFirstDiscard = std::stoi(need(a));
        else if (a == "--max-second-discard") opt.maxSecondDiscard = std::stoi(need(a));
        else if (a == "--materialize-dead-from") opt.materializeDeadFrom = std::stoi(need(a));
        else throw std::runtime_error("Unknown argument: " + a);
    }
    if (opt.chips == std::numeric_limits<int>::min()) {
        opt.chips = (opt.joker == Joker::Wanda) ? 80 : 0;
    }
    return opt;
}

static void validateOptions(const Options& opt) {
    if (opt.round != 1 && opt.round != 2) throw std::runtime_error("--round must be 1 or 2");
    if (popcount64(opt.hand) != 5) throw std::runtime_error("--hand must contain exactly 5 cards");
    if (opt.hand & opt.dead) throw std::runtime_error("--hand and --dead overlap");
    if (opt.prevKept & ~opt.hand) throw std::runtime_error("--prev-kept must be a subset of --hand");
    if (opt.objective != "ev") throw std::runtime_error("--objective must be ev");
    if (opt.maxFirstDiscard < 0 || opt.maxFirstDiscard > 5) throw std::runtime_error("--max-first-discard must be 0..5");
    if (opt.maxSecondDiscard < 0 || opt.maxSecondDiscard > 5) throw std::runtime_error("--max-second-discard must be 0..5");
    if (opt.top <= 0) throw std::runtime_error("--top must be positive");
}

static void printRound2Results(const std::vector<MoveEval>& moves, const Options& opt) {
    if (moves.empty()) {
        std::cout << "No legal moves.\n";
        return;
    }
    const MoveEval& best = moves.front();
    std::cout << "Joker: " << jokerName(opt.joker) << "\n";
    std::cout << "Round: 2\n";
    std::cout << "Hand: " << maskToString(opt.hand) << "\n";
    std::cout << "Dead: " << maskToString(opt.dead) << "\n";
    std::cout << "Objective: " << opt.objective << "\n\n";
    std::cout << "Best discard: " << maskToString(best.discard) << "\n";
    std::cout << "Keep:         " << maskToString(best.keep) << "\n";
    std::cout << std::fixed << std::setprecision(6);
    std::cout << "Expected score: " << best.ev << "\n";
    std::cout << "Final outcomes: " << best.outcomes << "\n\n";

    std::cout << "Top candidates:\n";
    int n = std::min<int>(opt.top, moves.size());
    for (int i = 0; i < n; ++i) {
        const auto& m = moves[i];
        std::cout << std::setw(2) << (i + 1) << ". discard " << std::left << std::setw(22)
                  << maskToString(m.discard) << std::right
                  << " EV=" << std::setw(12) << m.ev;
        std::cout << "  outcomes=" << m.outcomes << "\n";
    }
}

static void printRound1Results(const std::vector<Round1Result>& moves, const Options& opt) {
    if (moves.empty()) {
        std::cout << "No legal moves.\n";
        return;
    }
    const auto& best = moves.front();
    std::cout << "Joker: " << jokerName(opt.joker) << "\n";
    std::cout << "Round: 1\n";
    std::cout << "Hand: " << maskToString(opt.hand) << "\n";
    std::cout << "Objective: exact EV\n\n";
    std::cout << "Best discard: " << maskToString(best.discard) << "\n";
    std::cout << "Keep:         " << maskToString(best.keep) << "\n";
    std::cout << std::fixed << std::setprecision(6);
    std::cout << "Expected final score under optimal round-2 play: " << best.ev << "\n";
    std::cout << "First replacement states averaged: " << best.firstReplacementStates << "\n\n";

    std::cout << "Top candidates:\n";
    int n = std::min<int>(opt.top, moves.size());
    for (int i = 0; i < n; ++i) {
        const auto& m = moves[i];
        std::cout << std::setw(2) << (i + 1) << ". discard " << std::left << std::setw(22)
                  << maskToString(m.discard) << std::right
                  << " EV=" << std::setw(12) << m.ev
                  << "  first-states=" << m.firstReplacementStates << "\n";
    }
}

int main(int argc, char** argv) {
    try {
        Options opt = parseArgs(argc, argv);
        validateOptions(opt);

        AggTable table = getAggTable(FULL_DECK_N, opt.joker, opt.cacheDir, opt.useCache, opt.verbose);
        if (opt.round == 2) {
            auto moves = solveRound2EVAll(table, nullptr, opt.joker, opt.hand, opt.dead,
                                          opt.prevKept, opt.chips, opt.mult, opt.maxSecondDiscard);
            printRound2Results(moves, opt);
        } else {
            auto moves = solveRound1EVAll(table, opt.joker, opt.hand, opt.chips, opt.mult,
                                          opt.maxFirstDiscard, opt.maxSecondDiscard,
                                          opt.materializeDeadFrom, opt.verbose);
            printRound1Results(moves, opt);
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n\n";
        std::cerr << "Run with --help for usage.\n";
        return 1;
    }
}
#endif
