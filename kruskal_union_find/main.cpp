#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <print>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "kruskal_union_find.h"
#include "kruskal_union_find_test.h"
#include "measurements.h"

namespace {

    int run_files(std::span<const std::string> files, bool trace) {
        int status = 0;
        for (auto [i, path] : std::views::enumerate(files)) {
            const auto graph = loadGraph(path);
            if (!graph) {
                std::println(stderr, "{}{}{}", ansi::bold_red(), graph.error(), ansi::reset());
                status = 1;
                continue;
            }
            print_kruskal_metrics(measure_kruskal_variants(path, *graph, trace));
            if (static_cast<std::size_t>(i) + 1 < files.size()) {
                wait_for_enter("Press [ENTER] for next graph...");
            }
        }
        return status;
    }

    [[nodiscard]] std::vector<std::filesystem::path> find_txt_files() {
        namespace fs = std::filesystem;
        std::vector<fs::path> files;

        auto scan_dir = [&](const fs::path& dir) {
            std::error_code ec;
            for (const auto& entry : fs::directory_iterator(dir, ec)) {
                if (entry.is_regular_file(ec) && entry.path().extension() == ".txt") {
                    files.push_back(entry.path());
                }
            }
            };

        scan_dir(".");
        if (files.empty()) {
            scan_dir("../..");
        }

        std::ranges::sort(files, {}, [](const fs::path& p) { return p.filename().string(); });
        return files;
    }

    int run_interactive_menu() {
        while (true) {
            const auto txt_files = find_txt_files();

            std::println("\n{}Select input to run:{}", ansi::bold_cyan(), ansi::reset());
            std::println("  [0] Synthetic benchmark suite");
            for (std::size_t i = 0; i < txt_files.size(); ++i) {
                std::println("  [{}] {}", i + 1, txt_files[i].filename().string());
            }
            std::println("  [t] Run Catch2 unit tests");
            std::println("  [q] Quit");
            std::print("Choice (append 't' for trace, e.g. 1t): ");
            std::fflush(stdout);

            std::string choice;
            if (!(std::cin >> choice) || choice == "q" || choice == "Q") {
                return 0;
            }

            if (choice == "t" || choice == "T") {
                clear_screen();
                std::println("");
                Catch::Session session;
                const int test_status = session.run();
                std::println("");
                wait_for_enter(test_status == 0
                    ? "All tests passed. Press [ENTER] to return to menu..."
                    : "Some tests failed. Press [ENTER] to return to menu...");
                clear_screen();
                continue;
            }

            const bool trace = choice.ends_with('t') || choice.ends_with('T');
            if (trace) {
                choice.pop_back();
            }

            std::size_t idx = 0;
            const auto [ptr, ec] = std::from_chars(choice.data(), choice.data() + choice.size(), idx);
            if (ec != std::errc{} || ptr != choice.data() + choice.size()) {
                clear_screen();
                std::println("{}Invalid input. Enter a number (e.g. 1 or 1t), 't' for tests, or 'q' to quit.{}",
                    ansi::bold_red(), ansi::reset());
                continue;
            }

            std::println("");
            if (idx == 0) {
                clear_screen();
                run_kruskal_measurements_suite();
                wait_for_enter("Press [ENTER] to return to menu...");
                clear_screen();
            }
            else if (idx >= 1 && idx <= txt_files.size()) {
                clear_screen();
                const std::string selected = txt_files[idx - 1].string();
                run_files(std::span{ &selected, 1 }, trace);
                wait_for_enter("Press [ENTER] to return to menu...");
                clear_screen();
            }
            else {
                clear_screen();
                std::println("{}Option [{}] is out of range.{}", ansi::bold_red(), idx, ansi::reset());
            }
        }
    }

    bool is_catch2_arg(std::string_view arg) noexcept {
        return (arg.starts_with('-') && arg != "--trace" && arg != "--bench" && arg != "--test")
            || arg.starts_with('[')
            || arg.starts_with('~')
            || arg.contains('*');
    }

} // namespace

int main(int argc, char* argv[]) {
    const auto raw_args = std::span(argv + 1, argc > 1 ? static_cast<std::size_t>(argc - 1) : 0uz)
        | std::views::transform([](const char* s) { return std::string_view{ s }; });

    if (argc <= 1) {
        return run_interactive_menu();
    }

    if (std::ranges::contains(raw_args, "--test")) {
        return Catch::Session().run(1, argv);
    }

    if (std::ranges::any_of(raw_args, is_catch2_arg)) {
        return Catch::Session().run(argc, argv);
    }

    if (std::ranges::contains(raw_args, "--bench")) {
        run_kruskal_measurements_suite();
        return 0;
    }

    const bool trace = std::ranges::contains(raw_args, "--trace");
    const auto files = raw_args
        | std::views::filter([](std::string_view arg) { return arg != "--trace"; })
        | std::ranges::to<std::vector<std::string>>();

    return run_files(files, trace);
}