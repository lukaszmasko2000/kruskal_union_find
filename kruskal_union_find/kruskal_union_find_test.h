#pragma once

#include "catch_amalgamated.hpp"
#include "kruskal_union_find.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>

static_assert(!UnionFind<false, false>::by_rank && !UnionFind<false, false>::path_compression);
static_assert(UnionFind<true, true>::by_rank&& UnionFind<true, true>::path_compression);

namespace {

    [[nodiscard]] Graph makeGraph(std::initializer_list<Node> nodes, std::initializer_list<Edge> edges) {
        Graph g;
        g.nodes.reserve(nodes.size());
        for (const Node& n : nodes) g.nodes.push_back(n);
        g.edges.reserve(edges.size());
        for (const Edge& e : edges) g.edges.push_back(e);
        return g;
    }

} // namespace

TEST_CASE("sorting::quicksort - 3-way partition correctness", "[kruskal][sort]") {
    SECTION("Empty and single-element spans") {
        dynamic_array<Edge> empty;
        sorting::quicksort(std::span<Edge>{ empty.data(), empty.size() });
        REQUIRE(empty.empty());

        dynamic_array<Edge> single;
        single.push_back({ 0, 1, 4.5 });
        sorting::quicksort(std::span<Edge>{ single.data(), single.size() });
        REQUIRE(single.size() == 1);
        REQUIRE(single[0].weight == Catch::Approx(4.5));
    }

    SECTION("Reverse-sorted and duplicate weights") {
        dynamic_array<Edge> edges;
        for (const Edge& e : {
            Edge{ 0, 1, 9.0 }, Edge{ 1, 2, 5.0 }, Edge{ 2, 3, 5.0 },
            Edge{ 3, 4, 1.0 }, Edge{ 4, 0, 5.0 }, Edge{ 0, 2, -2.5 }
            }) {
            edges.push_back(e);
        }
        sorting::quicksort(std::span<Edge>{ edges.data(), edges.size() });

        REQUIRE(std::ranges::is_sorted(edges, {}, &Edge::weight));
    }
}

TEST_CASE("UnionFind - Compile-time policy specialization and path flattening", "[kruskal][dsu]") {
    SECTION("Path compression specialization flattens deep chain on find") {
        UnionFind<false, true> uf(5);
        uf.unite(0, 1);
        uf.unite(1, 2);
        uf.unite(2, 3);
        uf.unite(3, 4);

        REQUIRE(uf.find(0) == 4);
        const std::size_t visitedBefore = uf.visited();
        REQUIRE(uf.find(0) == 4);
        REQUIRE(uf.visited() - visitedBefore == 2);
    }

    SECTION("Naive specialization preserves deep chain without compression") {
        UnionFind<false, false> uf(5);
        uf.unite(0, 1);
        uf.unite(1, 2);
        uf.unite(2, 3);
        uf.unite(3, 4);

        REQUIRE(uf.find(0) == 4);
        const std::size_t visitedBefore = uf.visited();
        REQUIRE(uf.find(0) == 4);
        REQUIRE(uf.visited() - visitedBefore == 5);
    }
}

TEST_CASE("kruskal - Degenerate and boundary graphs", "[kruskal][edge-cases]") {
    SECTION("Empty graph (0 nodes, 0 edges)") {
        const Graph g{};
        for (Variant v : ALL_VARIANTS) {
            const auto r = kruskal(g, v);
            REQUIRE(r.mst.empty());
            REQUIRE(r.totalWeight == Catch::Approx(0.0));
            REQUIRE(verifyMst(g, r));
        }
    }

    SECTION("Single node with self-loop") {
        const Graph g = makeGraph({ { 0.0, 0.0 } }, { { 0, 0, 10.0 } });
        for (Variant v : ALL_VARIANTS) {
            const auto r = kruskal(g, v);
            REQUIRE(r.mst.empty());
            REQUIRE(r.totalWeight == Catch::Approx(0.0));
            REQUIRE(verifyMst(g, r));
        }
    }

    SECTION("Disconnected graph produces minimum spanning forest") {
        const Graph g = makeGraph(
            { { 0, 0 },{ 1, 0 },{ 5, 0 },{ 6, 0 },{ 9, 0 } },
            { { 0, 1, 3.0 },{ 2, 3, 2.0 },{ 3, 4, 4.0 },{ 2, 4, 10.0 } }
        );
        for (Variant v : ALL_VARIANTS) {
            const auto r = kruskal(g, v);
            REQUIRE(r.mst.size() == 3);
            REQUIRE(r.totalWeight == Catch::Approx(9.0));
            REQUIRE(verifyMst(g, r));
        }
    }

    SECTION("Parallel edges and negative weights") {
        const Graph g = makeGraph(
            { { 0, 0 },{ 1, 0 },{ 0, 1 } },
            { { 0, 1, 5.0 },{ 0, 1, -3.5 },{ 1, 2, 2.0 },{ 0, 2, 1.0 } }
        );
        for (Variant v : ALL_VARIANTS) {
            const auto r = kruskal(g, v);
            REQUIRE(r.mst.size() == 2);
            REQUIRE(r.totalWeight == Catch::Approx(-2.5));
            REQUIRE(verifyMst(g, r));
        }
    }
}

TEST_CASE("kruskal - All 4 Union-Find variants agree & heuristics reduce work", "[kruskal][variants]") {
    std::mt19937_64 rng(2026);
    const Graph g = randomGraph(150, 900, rng);

    const auto rNaive = kruskal<false, false>(g);
    const auto rComp = kruskal<false, true>(g);
    const auto rRank = kruskal<true, false>(g);
    const auto rBoth = kruskal<true, true>(g);

    REQUIRE(verifyMst(g, rNaive));
    REQUIRE(verifyMst(g, rComp));
    REQUIRE(verifyMst(g, rRank));
    REQUIRE(verifyMst(g, rBoth));

    REQUIRE(rComp.totalWeight == Catch::Approx(rNaive.totalWeight));
    REQUIRE(rRank.totalWeight == Catch::Approx(rNaive.totalWeight));
    REQUIRE(rBoth.totalWeight == Catch::Approx(rNaive.totalWeight));

    REQUIRE(rBoth.findVisited <= rNaive.findVisited);
}

TEST_CASE("kruskal - Trace recording and randomized property verification", "[kruskal][property]") {
    SECTION("Trace recording captures Accept and SkipCycle events") {
        const Graph graph = makeGraph(
            { { 0, 0 },{ 1, 0 },{ 0, 1 },{ 2, 0 } },
            { { 0, 1, 1.0 },{ 1, 2, 2.0 },{ 0, 2, 3.0 },{ 2, 3, 4.0 } }
        );

        const auto untraced = kruskal<true, true>(graph, false);
        REQUIRE(untraced.traceSteps.empty());

        const auto traced = kruskal<true, true>(graph, true);
        REQUIRE(traced.traceSteps.size() == 4);
        REQUIRE(traced.traceSteps[0].action == KruskalAction::Accept);
        REQUIRE(traced.traceSteps[1].action == KruskalAction::Accept);
        REQUIRE(traced.traceSteps[2].action == KruskalAction::SkipCycle);
        REQUIRE(traced.traceSteps[3].action == KruskalAction::Accept);
    }

    SECTION("150 random graphs verified against reference Prim across all variants") {
        std::mt19937_64 rng(777);
        for (int i = 0; i < 150; ++i) {
            const std::size_t n = 1 + (rng() % 60);
            const std::size_t m = rng() % (n * 3);
            const Graph g = randomGraph(n, m, rng);

            const double expected = kruskal<false, false>(g).totalWeight;
            for (Variant v : ALL_VARIANTS) {
                const auto r = kruskal(g, v);
                CAPTURE(i, n, m, v.unionByRank, v.pathCompression);
                REQUIRE(verifyMst(g, r));
                REQUIRE(r.totalWeight == Catch::Approx(expected));
            }
        }
    }
}

TEST_CASE("loadGraph - File parsing and validation", "[kruskal][io]") {
    namespace fs = std::filesystem;
    const fs::path tmp = fs::temp_directory_path() / "kruskal_catch2_test.txt";

    SECTION("Loads valid graph file") {
        {
            std::ofstream out(tmp);
            out << "3\n0 0\n1 0\n0 1\n3\n0 1 1.5\n1 2 2.5\n0 2 3.0\n";
        }
        const auto g = loadGraph(tmp.string());
        fs::remove(tmp);

        REQUIRE(g.has_value());
        REQUIRE(g->nodes.size() == 3);
        REQUIRE(g->edges.size() == 3);
    }

    SECTION("Rejects out-of-bounds vertex index") {
        {
            std::ofstream out(tmp);
            out << "2\n0 0\n1 1\n1\n0 5 1.0\n";
        }
        const auto g = loadGraph(tmp.string());
        fs::remove(tmp);

        REQUIRE_FALSE(g.has_value());
    }

    SECTION("Returns error when file does not exist") {
        const auto g = loadGraph((fs::temp_directory_path() / "nonexistent_kruskal_graph.txt").string());
        REQUIRE_FALSE(g.has_value());
    }
}

TEST_CASE("kruskal - Performance benchmarks (V=10,000, E=50,000)", "[!benchmark][kruskal]") {
    std::mt19937_64 rng(999);
    const Graph g = randomGraph(10'000uz, 50'000uz, rng);

    BENCHMARK("Naive (no rank, no compression)") {
        return kruskal<false, false>(g).mst.size();
    };

    BENCHMARK("Path Compression only") {
        return kruskal<false, true>(g).mst.size();
    };

    BENCHMARK("Union-By-Rank only") {
        return kruskal<true, false>(g).mst.size();
    };

    BENCHMARK("Union-By-Rank + Path Compression") {
        return kruskal<true, true>(g).mst.size();
    };
}