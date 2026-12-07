#pragma once

#include "kruskal_union_find.h"

#include <cstdio>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <format>
#include <print>
#include <random>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <conio.h>
#include <io.h>
#define IS_TERMINAL() (_isatty(_fileno(stdout)) != 0)
#else
#include <termios.h>
#include <unistd.h>
#define IS_TERMINAL() (isatty(STDOUT_FILENO) != 0)
#endif

namespace ansi {
    inline bool enabled() {
        static const bool is_tty = [] {
            if (!IS_TERMINAL()) return false;
#ifdef _WIN32
            HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
            DWORD mode = 0;
            if (hOut != INVALID_HANDLE_VALUE && GetConsoleMode(hOut, &mode)) {
                SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
            }
#endif
            return true;
            }();
        return is_tty;
    }

    inline std::string_view code(std::string_view seq) noexcept {
        return enabled() ? seq : "";
    }

    inline std::string_view reset()       noexcept { return code("\033[0m"); }
    inline std::string_view gray()        noexcept { return code("\033[90m"); }
    inline std::string_view bold_white()  noexcept { return code("\033[1;97m"); }
    inline std::string_view bold_cyan()   noexcept { return code("\033[1;36m"); }
    inline std::string_view bold_yellow() noexcept { return code("\033[1;33m"); }
    inline std::string_view bold_green()  noexcept { return code("\033[1;32m"); }
    inline std::string_view bold_red()    noexcept { return code("\033[1;31m"); }
} // namespace ansi


inline int read_single_key() {
#ifdef _WIN32
    return _getch();
#else
    termios oldt{};
    tcgetattr(STDIN_FILENO, &oldt);
    termios newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    const int ch = std::getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    return ch;
#endif
}

inline void wait_for_enter(std::string_view prompt = "Press [ENTER] to continue...") {
    if (!IS_TERMINAL()) return;

    std::print("{}{}{}", ansi::bold_yellow(), prompt, ansi::reset());
    std::fflush(stdout);

    while (true) {
        const int ch = read_single_key();
        if (ch == '\r' || ch == '\n') {
            break;
        }
#ifdef _WIN32
        if (ch == 0 || ch == 224) {
            (void)_getch(); // Consume second scan code for arrow/function keys
        }
#endif
    }
    std::println("");
}

inline void clear_screen() {
    if (!IS_TERMINAL()) return;

    (void)ansi::enabled(); // Ensure ENABLE_VIRTUAL_TERMINAL_PROCESSING is active on Windows
    std::print("\033[2J\033[3J\033[H");
    std::fflush(stdout);
}


inline std::string format_duration(double seconds) {
    if (seconds < 60.0) {
        return std::format("{:.6f} s", seconds);
    }

    const auto ms_dur = std::chrono::round<std::chrono::milliseconds>(
        std::chrono::duration<double>(seconds)
    );
    const std::chrono::hh_mm_ss hms{ ms_dur };

    if (hms.hours().count() > 0) {
        return std::format("{}h {:02}m {:02}.{:03} s",
            hms.hours().count(),
            hms.minutes().count(),
            hms.seconds().count(),
            hms.subseconds().count());
    }

    return std::format("{}m {:02}.{:03} s",
        hms.minutes().count(),
        hms.seconds().count(),
        hms.subseconds().count());
}

struct VariantMetrics {
    Variant variant{};
    std::size_t mst_edges{};
    double total_weight{};
    bool verified{};

    double sort_s{};
    double loop_s{};
    double total_s{};

    std::size_t find_calls{};
    std::size_t find_visited{};
    double avg_hops_per_find{};
    double ns_per_find{};

    dynamic_array<KruskalTraceStep> trace_steps;
};

struct GraphExperimentMetrics {
    std::string label;
    std::size_t nodes_count{};
    std::size_t edges_count{};
    std::array<VariantMetrics, 4> variants{};
    std::string mst_preview;
};

inline std::string format_mst_preview(std::span<const Edge> mst, std::size_t max_edges = 6uz) {
    if (mst.empty()) {
        return "  (empty MST)\n";
    }

    std::string out;
    const std::size_t shown = std::min(mst.size(), max_edges);
    for (std::size_t i = 0; i < shown; ++i) {
        const auto& [u, v, w] = mst[i];
        out += std::format("  [{:>2}] ({:>5} -- {:<5})  weight = {:.6f}\n", i, u, v, w);
    }
    if (mst.size() > shown) {
        out += std::format("  ... (+{} more edges)\n", mst.size() - shown);
    }
    return out;
}

template <Variant V, bool IsBestVariant>
inline void measure_single_variant(
    GraphExperimentMetrics& exp,
    std::size_t slot,
    const Graph& g,
    bool trace,
    bool run_verify,
    std::size_t preview_edges
) {
    const bool record_trace = trace && IsBestVariant;
    KruskalResult r = kruskal<V.unionByRank, V.pathCompression>(g, record_trace);

    VariantMetrics vm{};
    vm.variant = V;
    vm.mst_edges = r.mst.size();
    vm.total_weight = r.totalWeight;
    vm.verified = run_verify ? verifyMst(g, r) : true;

    vm.sort_s = r.sortTime.count();
    vm.loop_s = r.loopTime.count();
    vm.total_s = r.totalTime.count();

    vm.find_calls = r.findCalls;
    vm.find_visited = r.findVisited;
    vm.avg_hops_per_find = r.findCalls > 0
        ? static_cast<double>(r.findVisited) / static_cast<double>(r.findCalls)
        : 0.0;
    vm.ns_per_find = r.findCalls > 0
        ? (vm.loop_s * 1e9) / static_cast<double>(r.findCalls)
        : 0.0;

    if constexpr (IsBestVariant) {
        if (record_trace) {
            vm.trace_steps = std::move(r.traceSteps);
        }
        exp.mst_preview = format_mst_preview(std::span<const Edge>{ r.mst.data(), r.mst.size() }, preview_edges);
    }

    exp.variants[slot] = std::move(vm);
}

inline GraphExperimentMetrics measure_kruskal_variants(
    std::string_view label,
    const Graph& g,
    bool trace = false,
    bool run_verify = true,
    std::size_t preview_edges = 6uz
) {
    GraphExperimentMetrics exp{};
    exp.label = std::string{ label };
    exp.nodes_count = g.nodes.size();
    exp.edges_count = g.edges.size();

    [&] <std::size_t... Is>(std::index_sequence<Is...>) {
        (measure_single_variant<ALL_VARIANTS[Is], (Is == ALL_VARIANTS.size() - 1)>(
            exp, Is, g, trace, run_verify, preview_edges), ...);
    }(std::make_index_sequence<ALL_VARIANTS.size()>{});

    return exp;
}

inline void print_kruskal_trace(std::span<const KruskalTraceStep> steps) {
    if (steps.empty()) return;

    constexpr std::size_t BOX_WIDTH = 110;
    const std::string single_line(BOX_WIDTH, '-');

    std::println(" {}[KRUSKAL EXECUTION TRACE - Rank + Compression ({} steps)]{}",
        ansi::bold_yellow(), steps.size(), ansi::reset());
    std::println("  {}{:>4} | {:<8} | {:<13} | {:<11} | {:<11} | {}{}",
        ansi::gray(), "Step", "Decision", "Edge (u, v)", "Weight", "Roots", "DSU Hops & Running MST", ansi::reset());
    std::println("  {}-----+----------+---------------+-------------+-------------+------------------------------------------{}",
        ansi::gray(), ansi::reset());

    for (std::size_t i = 0; i < steps.size(); ++i) {
        const auto& st = steps[i];
        const bool accepted = (st.action == KruskalAction::Accept);

        const std::string_view badge_color = accepted ? ansi::bold_green() : ansi::bold_red();
        const std::string_view badge_text = accepted ? "+ ACCEPT" : "x CYCLE ";

        const std::string edge_str = std::format("{:>4} -- {:<4}", st.edge.u, st.edge.v);
        const std::string roots_str = std::format("({:>3}, {:<3})", st.rootU, st.rootV);

        std::println("  {}#{:02}{} | {}{}{} | {} | {:>11.4f} | {} | {}+{} hops | mst: {} edges ({:.4f}){}",
            ansi::gray(), i + 1, ansi::reset(),
            badge_color, badge_text, ansi::reset(),
            edge_str,
            st.edge.weight,
            roots_str,
            ansi::gray(), st.visitedDelta, st.mstEdgesCount, st.runningWeight, ansi::reset());
    }

    std::println("{}{}{}", ansi::gray(), single_line, ansi::reset());
}

inline void print_kruskal_metrics(const GraphExperimentMetrics& exp) {
    constexpr std::size_t BOX_WIDTH = 110;
    const std::string double_line(BOX_WIDTH, '=');
    const std::string single_line(BOX_WIDTH, '-');

    const auto& best = exp.variants[3];
    const auto& naive = exp.variants[0];
    const bool all_verified = std::ranges::all_of(exp.variants, &VariantMetrics::verified);

    std::println("{}{}{}", ansi::gray(), double_line, ansi::reset());
    std::println(" {}Graph: {} | Nodes V = {} | Edges E = {} | MST Edges = {} | Total Weight = {:.6f}{}",
        ansi::bold_cyan(), exp.label, exp.nodes_count, exp.edges_count,
        best.mst_edges, best.total_weight, ansi::reset());
    std::println("{}{}{}", ansi::gray(), double_line, ansi::reset());

    if (!best.trace_steps.empty()) {
        print_kruskal_trace(std::span<const KruskalTraceStep>{ best.trace_steps.data(), best.trace_steps.size() });
    }

    std::println(" {}[UNION-FIND VARIANTS COMPARISON]{}", ansi::bold_yellow(), ansi::reset());
    std::println("  {}{:<23} | {:>10} | {:>10} | {:>10} | {:>12} | {:>7} | {:>8}{}",
        ansi::gray(), "Variant (Rank / Comp)", "Sort Time", "Loop Time", "Find Calls", "Visited", "Hops/Op", "Loop Spd", ansi::reset());
    std::println("  {}------------------------+------------+------------+------------+--------------+---------+---------{}",
        ansi::gray(), ansi::reset());

    for (const auto& vm : exp.variants) {
        const double speedup = (vm.loop_s > 0.0 && naive.loop_s > 0.0)
            ? naive.loop_s / vm.loop_s
            : 1.0;

        const std::string_view name_color = (vm.variant.unionByRank && vm.variant.pathCompression)
            ? ansi::bold_green()
            : ansi::bold_white();

        std::println("  {}{:<23}{} | {:>8.3f}ms | {:>8.3f}ms | {:>10} | {:>12} | {:>7.2f} | {}{:>6.2f}x{}",
            name_color, vm.variant.label(), ansi::reset(),
            vm.sort_s * 1000.0,
            vm.loop_s * 1000.0,
            vm.find_calls,
            vm.find_visited,
            vm.avg_hops_per_find,
            ansi::bold_cyan(), speedup, ansi::reset());
    }

    std::println("{}{}{}", ansi::gray(), single_line, ansi::reset());

    std::println(" {}[SUMMARY & INVARIANTS]{}", ansi::bold_yellow(), ansi::reset());
    std::println("  {:<26} {}|{} {} (avg {:.1f} ns/find on Rank+Compression)",
        "Best DSU loop time", ansi::gray(), ansi::reset(),
        format_duration(best.loop_s), best.ns_per_find);
    std::println("  {:<26} {}|{} {} -> {} nodes ({:.2f}x fewer pointer hops)",
        "Visited reduction", ansi::gray(), ansi::reset(),
        naive.find_visited, best.find_visited,
        best.find_visited > 0
        ? static_cast<double>(naive.find_visited) / static_cast<double>(best.find_visited)
        : 1.0);
    std::println("  {:<26} {}|{} {}{}{}",
        "MST invariant check", ansi::gray(), ansi::reset(),
        all_verified ? ansi::bold_green() : ansi::bold_red(),
        all_verified ? "PASS (all 4 variants match optimal MST)" : "FAIL",
        ansi::reset());

    std::println("{}{}{}", ansi::gray(), single_line, ansi::reset());
    std::println(" {}[MST EDGES PREVIEW]{}", ansi::bold_yellow(), ansi::reset());
    std::print("{}", exp.mst_preview);

    std::println("{}{}{}\n", ansi::gray(), double_line, ansi::reset());
}

inline void run_kruskal_measurements_suite() {
    std::mt19937_64 rng(42);
    constexpr std::array<std::pair<std::size_t, std::size_t>, 3> sizes{ {
        { 500uz,   2'500uz },
        { 2'000uz, 12'000uz },
        { 8'000uz, 50'000uz },
    } };

    for (const auto& [v, e] : sizes) {
        const Graph g = randomGraph(v, e, rng);
        const bool verify_flag = (v <= 2'000uz);
        const auto metrics = measure_kruskal_variants(
            std::format("random graph (V={}, E={})", v, e), g, false, verify_flag);
        print_kruskal_metrics(metrics);
    }
}