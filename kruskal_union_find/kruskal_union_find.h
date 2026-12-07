#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <fstream>
#include <limits>
#include <numeric>
#include <print>
#include <random>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "Tablica_Dynamiczna.h"

// ---------------------------------------------------------------------------
// Data structures
// ---------------------------------------------------------------------------

struct Node {
    double x{};
    double y{};
};

struct Edge {
    int u{};
    int v{};
    double weight{};

    friend constexpr bool operator==(const Edge&, const Edge&) noexcept = default;
};

struct Graph {
    dynamic_array<Node> nodes;
    dynamic_array<Edge> edges;
};

struct Variant {
    bool unionByRank{};
    bool pathCompression{};

    [[nodiscard]] constexpr std::string_view label() const noexcept {
        if (unionByRank && pathCompression)  return "Rank + Compression";
        if (unionByRank && !pathCompression) return "Union-By-Rank only";
        if (!unionByRank && pathCompression) return "Path Compression only";
        return "Naive (no heuristics)";
    }
};

inline constexpr std::array<Variant, 4> ALL_VARIANTS{ {
    { .unionByRank = false, .pathCompression = false },
    { .unionByRank = false, .pathCompression = true },
    { .unionByRank = true,  .pathCompression = false },
    { .unionByRank = true,  .pathCompression = true },
} };

enum class KruskalAction { Accept, SkipCycle };

struct KruskalTraceStep {
    KruskalAction action{};
    Edge edge{};
    int rootU{};
    int rootV{};
    std::size_t visitedDelta{};
    std::size_t mstEdgesCount{};
    double runningWeight{};
};

struct KruskalResult {
    dynamic_array<Edge> mst;
    double totalWeight{};
    std::chrono::duration<double> sortTime{};
    std::chrono::duration<double> loopTime{};
    std::chrono::duration<double> totalTime{};
    std::size_t findCalls{};
    std::size_t findVisited{};
    dynamic_array<KruskalTraceStep> traceSteps;
};

// ---------------------------------------------------------------------------
// Sorting (3-way QuickSort with median-of-three pivot)
// ---------------------------------------------------------------------------

namespace sorting {

    [[nodiscard]] constexpr double medianOfThree(double a, double b, double c) noexcept {
        if (a > b) std::swap(a, b);
        if (b > c) std::swap(b, c);
        if (a > b) std::swap(a, b);
        return b;
    }

    inline void quicksort(std::span<Edge> arr) {
        while (arr.size() > 1) {
            const auto pivot = medianOfThree(
                arr.front().weight,
                arr[arr.size() / 2].weight,
                arr.back().weight
            );

            auto lt = 0uz, i = 0uz, gt = arr.size();
            while (i < gt) {
                if (arr[i].weight < pivot)      std::swap(arr[lt++], arr[i++]);
                else if (arr[i].weight > pivot) std::swap(arr[i], arr[--gt]);
                else                            ++i;
            }

            auto left = arr.first(lt);
            auto right = arr.subspan(gt);
            if (left.size() < right.size()) {
                quicksort(left);
                arr = right;
            }
            else {
                quicksort(right);
                arr = left;
            }
        }
    }

} // namespace sorting

// ---------------------------------------------------------------------------
// Disjoint Set Union (Policy-Specialized Union-Find backed by dynamic_array)
// ---------------------------------------------------------------------------

template <bool ByRank, bool PathCompression>
class UnionFind {
    struct EmptyStorage {};

public:
    static constexpr bool by_rank = ByRank;
    static constexpr bool path_compression = PathCompression;

    explicit UnionFind(std::size_t n) {
        parent_.reserve(n);
        if constexpr (ByRank) {
            rank_.reserve(n);
        }
        for (std::size_t i = 0; i < n; ++i) {
            parent_.push_back(static_cast<int>(i));
            if constexpr (ByRank) {
                rank_.push_back(0);
            }
        }
    }

    [[nodiscard]] int find(int i) {
        ++calls_;
        ++visited_;

        int root = i;
        while (parent_[root] != root) {
            root = parent_[root];
            ++visited_;
        }

        if constexpr (PathCompression) {
            while (parent_[i] != root) {
                const auto next = parent_[i];
                parent_[i] = root;
                i = next;
            }
        }

        return root;
    }

    void unite(int rootI, int rootJ) {
        if (rootI == rootJ) return;

        if constexpr (!ByRank) {
            parent_[rootI] = rootJ;
        }
        else {
            if (rank_[rootI] < rank_[rootJ]) {
                parent_[rootI] = rootJ;
            }
            else if (rank_[rootI] > rank_[rootJ]) {
                parent_[rootJ] = rootI;
            }
            else {
                parent_[rootJ] = rootI;
                ++rank_[rootI];
            }
        }
    }

    [[nodiscard]] std::size_t calls() const noexcept { return calls_; }
    [[nodiscard]] std::size_t visited() const noexcept { return visited_; }

private:
    dynamic_array<int> parent_;
    std::conditional_t<ByRank, dynamic_array<int>, EmptyStorage> rank_{};
    std::size_t calls_{};
    std::size_t visited_{};
};

// ---------------------------------------------------------------------------
// Timing, I/O, Kruskal MST, and Verification
// ---------------------------------------------------------------------------

template <typename F>
[[nodiscard]] std::chrono::duration<double> measure(F&& f) {
    const auto start = std::chrono::steady_clock::now();
    std::forward<F>(f)();
    return std::chrono::steady_clock::now() - start;
}

[[nodiscard]] constexpr std::string_view yesNo(bool b) noexcept { return b ? "TAK" : "NIE"; }

[[nodiscard]] inline std::expected<Graph, std::string> loadGraph(const std::string& filename) {
    std::ifstream file(filename);
    if (!file) {
        return std::unexpected(std::format(
            "Nie mozna otworzyc pliku: {}. Upewnij sie, ze plik istnieje w katalogu.", filename));
    }

    Graph g;
    auto n{0uz};
    if (!(file >> n)) {
        return std::unexpected(std::format("Bledny format pliku (liczba wezlow): {}", filename));
    }
    g.nodes.reserve(n);
    for (auto i = 0uz; i < n; ++i) {
        Node node{};
        if (!(file >> node.x >> node.y)) {
            return std::unexpected(std::format("Bledny format wspolrzednych wezlow w pliku: {}", filename));
        }
        g.nodes.push_back(node);
    }

    auto e{0uz};
    if (!(file >> e)) {
        return std::unexpected(std::format("Bledny format pliku (liczba krawedzi): {}", filename));
    }
    g.edges.reserve(e);
    for (auto i = 0uz; i < e; ++i) {
        Edge edge{};
        if (!(file >> edge.u >> edge.v >> edge.weight)) {
            return std::unexpected(std::format("Bledny format listy krawedzi w pliku: {}", filename));
        }
        g.edges.push_back(edge);
    }

    const auto badIndex = [n](int idx) { return idx < 0 || static_cast<std::size_t>(idx) >= n; };
    if (std::ranges::any_of(g.edges, [&](const Edge& ed) { return badIndex(ed.u) || badIndex(ed.v); })) {
        return std::unexpected(std::format("Krawedz z nieistniejacym wezlem w pliku: {}", filename));
    }
    return g;
}

template <bool ByRank, bool PathCompression>
[[nodiscard]] inline KruskalResult kruskal(const Graph& g, bool trace = false) {
    KruskalResult result;

    result.totalTime = measure([&] {
        dynamic_array<Edge> sorted;
        sorted.reserve(g.edges.size());
        for (const Edge& edge : g.edges) {
            sorted.push_back(edge);
        }

        result.sortTime = measure([&] {
            sorting::quicksort(std::span<Edge>{ sorted.data(), sorted.size() });
            });

        UnionFind<ByRank, PathCompression> uf(g.nodes.size());
        const auto target = g.nodes.empty() ? 0 : g.nodes.size() - 1;
        result.mst.reserve(target);
        if (trace) {
            result.traceSteps.reserve(sorted.size());
        }

        result.loopTime = measure([&] {
            for (const auto& edge : sorted) {
                if (result.mst.size() == target) break;

                const auto visitedBefore = uf.visited();
                const auto rootU = uf.find(edge.u);
                const auto rootV = uf.find(edge.v);
                const auto visitedDelta = uf.visited() - visitedBefore;

                if (rootU == rootV) {
                    if (trace) {
                        result.traceSteps.push_back({
                            .action = KruskalAction::SkipCycle,
                            .edge = edge,
                            .rootU = rootU,
                            .rootV = rootV,
                            .visitedDelta = visitedDelta,
                            .mstEdgesCount = result.mst.size(),
                            .runningWeight = result.totalWeight
                            });
                    }
                    continue;
                }

                result.mst.push_back(edge);
                result.totalWeight += edge.weight;
                uf.unite(rootU, rootV);

                if (trace) {
                    result.traceSteps.push_back({
                        .action = KruskalAction::Accept,
                        .edge = edge,
                        .rootU = rootU,
                        .rootV = rootV,
                        .visitedDelta = visitedDelta,
                        .mstEdgesCount = result.mst.size(),
                        .runningWeight = result.totalWeight
                        });
                }
            }
            });

        result.findCalls = uf.calls();
        result.findVisited = uf.visited();
        });

    return result;
}

[[nodiscard]] inline KruskalResult kruskal(const Graph& g, Variant variant, bool trace = false) {
    if (variant.unionByRank) {
        return variant.pathCompression
            ? kruskal<true, true>(g, trace)
            : kruskal<true, false>(g, trace);
    }
    return variant.pathCompression
        ? kruskal<false, true>(g, trace)
        : kruskal<false, false>(g, trace);
}

[[nodiscard]] inline double referencePrimWeight(const Graph& g) {
    const auto n = g.nodes.size();
    if (n <= 1) return 0.0;

    std::vector<std::vector<std::pair<int, double>>> adj(n);
    for (const auto& [u, v, w] : g.edges) {
        if (u == v) continue;
        adj[u].emplace_back(v, w);
        adj[v].emplace_back(u, w);
    }

    constexpr double INF = std::numeric_limits<double>::infinity();
    std::vector<double> minEdge(n, INF);
    std::vector<bool> inTree(n, false);
    double total = 0.0;

    for (std::size_t start = 0; start < n; ++start) {
        if (inTree[start]) continue;
        minEdge[start] = 0.0;

        for (std::size_t step = 0; step < n; ++step) {
            int best = -1;
            for (std::size_t v = 0; v < n; ++v) {
                if (!inTree[v] && (best == -1 || minEdge[v] < minEdge[best])) {
                    best = static_cast<int>(v);
                }
            }
            if (best == -1 || minEdge[best] == INF) break;

            inTree[best] = true;
            total += minEdge[best];

            for (const auto& [to, w] : adj[best]) {
                if (!inTree[to] && w < minEdge[to]) {
                    minEdge[to] = w;
                }
            }
        }
    }
    return total;
}

[[nodiscard]] inline bool verifyMst(const Graph& g, const KruskalResult& r, double eps = 1e-7) {
    const auto n = g.nodes.size();
    if (n == 0) return r.mst.empty() && r.totalWeight == 0.0;

    UnionFind<true, true> mstUf(n);
    auto recomputedWeight = 0.0;
    for (const auto& e : r.mst) {
        if (e.u < 0 || static_cast<std::size_t>(e.u) >= n ||
            e.v < 0 || static_cast<std::size_t>(e.v) >= n) {
            return false;
        }
        const int ru = mstUf.find(e.u);
        const int rv = mstUf.find(e.v);
        if (ru == rv) return false;
        mstUf.unite(ru, rv);
        recomputedWeight += e.weight;
    }

    if (std::abs(recomputedWeight - r.totalWeight) > eps * std::max(1.0, std::abs(recomputedWeight))) {
        return false;
    }

    UnionFind<true, true> fullUf(n);
    auto fullComponents = n;
    for (const auto& e : g.edges) {
        const auto ru = fullUf.find(e.u);
        const auto rv = fullUf.find(e.v);
        if (ru != rv) {
            fullUf.unite(ru, rv);
            --fullComponents;
        }
    }
    if (r.mst.size() != n - fullComponents) return false;

    const auto expectedWeight = referencePrimWeight(g);
    return std::abs(r.totalWeight - expectedWeight) <= eps * std::max(1.0, std::abs(expectedWeight));
}

[[nodiscard]] inline Graph randomGraph(std::size_t n, std::size_t m, std::mt19937_64& rng) {
    std::uniform_real_distribution<double> coord(-1000.0, 1000.0);
    std::uniform_real_distribution<double> weightDist(0.1, 500.0);

    Graph g;
    g.nodes.reserve(n);
    for (auto i = 0uz; i < n; ++i) {
        g.nodes.push_back({ coord(rng), coord(rng) });
    }

    if (n <= 1 || m == 0) return g;

    g.edges.reserve(m);
    const auto treeEdges = std::min(m, n - 1);
    for (auto i = 1uz; i <= treeEdges; ++i) {
        std::uniform_int_distribution<int> parentDist(0, static_cast<int>(i - 1));
        g.edges.push_back({ parentDist(rng), static_cast<int>(i), weightDist(rng) });
    }

    std::uniform_int_distribution<int> nodeDist(0, static_cast<int>(n - 1));
    while (g.edges.size() < m) {
        auto u = nodeDist(rng);
        auto v = nodeDist(rng);
        if (u == v) v = (u + 1) % static_cast<int>(n);
        g.edges.push_back({ u, v, weightDist(rng) });
    }

    std::ranges::shuffle(g.edges, rng);
    return g;
}

inline void printResult(Variant variant, const KruskalResult& r) {
    std::println("  [Wariant] Union-By-Rank: {} | Path-Compression: {}",
        yesNo(variant.unionByRank), yesNo(variant.pathCompression));
    std::println("    - Liczba krawedzi w MST:    {}", r.mst.size());
    std::println("    - Suma wag MST:             {:.6f}", r.totalWeight);
    std::println("    - Czas sortowania:          {:.6f} s", r.sortTime.count());
    std::println("    - Czas glownej petli:       {:.6f} s", r.loopTime.count());
    std::println("    - Wywolania find:           {}", r.findCalls);
    std::println("    - Odwiedzone wezly w find:  {}\n", r.findVisited);
}