/**
 * @file test_robustness.cpp
 * @brief 異常系・不変条件・設定の検証テスト
 * @author toge (toge.mail@gmail.com)
 * @date 2026-01-01
 * @copyright Copyright (c) 2026 toge(toge.mail@gmail.com)
 */
#include <catch2/catch_all.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "txtchartpp/txtchart.hpp"

using namespace txtchart;

namespace {

double const nan_value = std::numeric_limits<double>::quiet_NaN();
double const inf_value = std::numeric_limits<double>::infinity();

std::size_t count_lines(std::string const& s) {
    if (s.empty()) {
        return 0;
    }
    return static_cast<std::size_t>(std::count(s.begin(), s.end(), '\n')) + 1;
}

void check_all_throw(std::vector<double> const& series, std::vector<std::vector<double>> const& multi,
                     Config const& cfg) {
    CHECK_THROWS_AS(plot(series, cfg), std::invalid_argument);
    CHECK_THROWS_AS(plot(multi, cfg), std::invalid_argument);
    CHECK_THROWS_AS(plot_braille(series, cfg), std::invalid_argument);
    CHECK_THROWS_AS(plot_braille(multi, cfg), std::invalid_argument);
    CHECK_THROWS_AS(bar(series, cfg), std::invalid_argument);
    CHECK_THROWS_AS(bar(multi, cfg), std::invalid_argument);
    CHECK_THROWS_AS(bar_block(series, cfg), std::invalid_argument);
    CHECK_THROWS_AS(bar_block(multi, cfg), std::invalid_argument);
    CHECK_THROWS_AS(vbar(series, cfg), std::invalid_argument);
    CHECK_THROWS_AS(vbar(multi, cfg), std::invalid_argument);
    CHECK_THROWS_AS(vbar_braille(series, cfg), std::invalid_argument);
    CHECK_THROWS_AS(vbar_braille(multi, cfg), std::invalid_argument);
}

} // namespace

TEST_CASE("異常値: ±inf をスキップしてクラッシュしない") {
    auto const series = std::vector<double>{1.0, inf_value, -inf_value, 2.0, nan_value, 3.0};
    auto const multi = std::vector<std::vector<double>>{series, {3.0, 2.0, 1.0}};
    auto const check_no_inf = [](std::string const& s) {
        CHECK(!s.empty());
        CHECK(s.find("inf") == std::string::npos);
        CHECK(s.find("nan") == std::string::npos);
    };
    check_no_inf(plot(series));
    check_no_inf(plot(multi));
    check_no_inf(plot_braille(series));
    check_no_inf(plot_braille(multi));
    check_no_inf(bar(series));
    check_no_inf(bar(multi));
    check_no_inf(bar_block(series));
    check_no_inf(bar_block(multi));
    check_no_inf(vbar(series));
    check_no_inf(vbar(multi));
    check_no_inf(vbar_braille(series));
    check_no_inf(vbar_braille(multi));
}

TEST_CASE("offset <= 0 は最小値 2 にクランプされる") {
    auto const series = std::vector<double>{1, 2, 3, 4};
    auto const multi = std::vector<std::vector<double>>{series, {4, 3, 2, 1}};
    Config clamp_cfg;
    clamp_cfg.offset = 2;
    for (int const bad_offset : {0, -1, -100}) {
        Config bad_cfg;
        bad_cfg.offset = bad_offset;
        CHECK(plot(series, bad_cfg) == plot(series, clamp_cfg));
        CHECK(plot(multi, bad_cfg) == plot(multi, clamp_cfg));
        CHECK(plot_braille(series, bad_cfg) == plot_braille(series, clamp_cfg));
        CHECK(plot_braille(multi, bad_cfg) == plot_braille(multi, clamp_cfg));
        CHECK(bar(series, bad_cfg) == bar(series, clamp_cfg));
        CHECK(bar(multi, bad_cfg) == bar(multi, clamp_cfg));
        CHECK(bar_block(series, bad_cfg) == bar_block(series, clamp_cfg));
        CHECK(bar_block(multi, bad_cfg) == bar_block(multi, clamp_cfg));
        CHECK(vbar(series, bad_cfg) == vbar(series, clamp_cfg));
        CHECK(vbar(multi, bad_cfg) == vbar(multi, clamp_cfg));
        CHECK(vbar_braille(series, bad_cfg) == vbar_braille(series, clamp_cfg));
        CHECK(vbar_braille(multi, bad_cfg) == vbar_braille(multi, clamp_cfg));
    }
}

TEST_CASE("Config の異常値は std::invalid_argument を送出する") {
    auto const series = std::vector<double>{1, 2, 3, 4};
    auto const multi = std::vector<std::vector<double>>{series, {4, 3, 2, 1}};

    Config cfg;
    cfg.min = nan_value;
    check_all_throw(series, multi, cfg);

    cfg = Config{};
    cfg.min = -inf_value;
    check_all_throw(series, multi, cfg);

    cfg = Config{};
    cfg.max = inf_value;
    check_all_throw(series, multi, cfg);

    cfg = Config{};
    cfg.max = nan_value;
    check_all_throw(series, multi, cfg);

    cfg = Config{};
    cfg.height = -1.0;
    check_all_throw(series, multi, cfg);

    cfg = Config{};
    cfg.height = 0.0;
    check_all_throw(series, multi, cfg);

    cfg = Config{};
    cfg.height = nan_value;
    check_all_throw(series, multi, cfg);

    cfg = Config{};
    cfg.height = inf_value;
    check_all_throw(series, multi, cfg);

    cfg = Config{};
    cfg.height = 1e20;
    check_all_throw(series, multi, cfg);
}

TEST_CASE("BrailleGrid: 負座標は無視され色配列も確保しない") {
    detail::BrailleGrid grid{1, 1};
    grid.set_pixel(-1, 0);
    grid.set_pixel(-1, 0, red);
    grid.set_pixel(0, -1, red);
    CHECK(grid.cells[0] == 0);
    CHECK(grid.cell_colors.empty());
}

TEST_CASE("BrailleGrid: fill_vline / append_line_to の境界") {
    detail::BrailleGrid grid{1, 1};
    grid.fill_vline(-1, 0, 10, red);
    grid.fill_vline(0, 10, 0, red);
    CHECK(grid.cells[0] == 0);
    CHECK(grid.cell_colors.empty());
    grid.fill_vline(0, 0, 3, red);
    CHECK(grid.cells[0] == 0x47);

    detail::BrailleGrid right{1, 1};
    right.fill_vline(1, 0, 3, red);
    CHECK(right.cells[0] == 0xB8);

    detail::BrailleGrid partial{2, 2};
    partial.fill_vline(0, 2, 5, red);
    CHECK(partial.cells[0] == 0x03);
    CHECK(partial.cells[2] == 0x44);

    detail::BrailleGrid clamped{2, 2};
    clamped.fill_vline(0, -5, 100, {});
    CHECK(clamped.cells[0] == 0x47);
    CHECK(clamped.cells[2] == 0x47);

    detail::BrailleGrid out_of_range{1, 1};
    out_of_range.fill_vline(2, 0, 3, red);
    CHECK(out_of_range.cells[0] == 0);
    CHECK(out_of_range.cell_colors.empty());

    std::string out = "x";
    grid.append_line_to(out, -1);
    grid.append_line_to(out, 1);
    CHECK(out == "x");
    grid.append_line_to(out, 0);
    std::string const expected = "x" + std::string(red) + "\xe2\xa1\x87" + std::string(reset);
    CHECK(out == expected);
}

TEST_CASE("不正な format は std::format_error を送出する") {
    auto const series = std::vector<double>{1, 2, 3, 4};
    auto const multi = std::vector<std::vector<double>>{series, {4, 3, 2, 1}};
    Config cfg;
    cfg.format = "{:q}";
    CHECK_THROWS_AS(plot(series, cfg), std::format_error);
    CHECK_THROWS_AS(plot(multi, cfg), std::format_error);
    CHECK_THROWS_AS(plot_braille(series, cfg), std::format_error);
    CHECK_THROWS_AS(plot_braille(multi, cfg), std::format_error);
    CHECK_THROWS_AS(bar(series, cfg), std::format_error);
    CHECK_THROWS_AS(bar(multi, cfg), std::format_error);
    CHECK_THROWS_AS(bar_block(series, cfg), std::format_error);
    CHECK_THROWS_AS(bar_block(multi, cfg), std::format_error);
    CHECK_THROWS_AS(vbar(series, cfg), std::format_error);
    CHECK_THROWS_AS(vbar(multi, cfg), std::format_error);
    CHECK_THROWS_AS(vbar_braille(series, cfg), std::format_error);
    CHECK_THROWS_AS(vbar_braille(multi, cfg), std::format_error);
}

TEST_CASE("colors / カスタムシンボルが全関数で適用される") {
    auto const series = std::vector<double>{1, 2, 3, 4};
    auto const multi = std::vector<std::vector<double>>{series, {4, 3, 2, 1}};
    Config cfg;
    cfg.colors = {red, blue};
    cfg.symbols = {"+", "-", "(", ")", "=", "/", "\\", "|", "|", "!"};
    cfg.bar_symbol = "*";

    auto const plot_s = plot(multi, cfg);
    CHECK(plot_s.find("\033[31m") != std::string::npos);
    CHECK(plot_s.find("\033[34m") != std::string::npos);
    CHECK(plot_s.find("+") != std::string::npos);
    CHECK(plot_braille(multi, cfg).find("\033[31m") != std::string::npos);
    CHECK(bar(series, cfg).find('*') != std::string::npos);
    CHECK(bar(series, cfg).find("\033[31m") != std::string::npos);
    CHECK(bar_block(series, cfg).find('*') != std::string::npos);
    CHECK(bar_block(series, cfg).find("\033[31m") != std::string::npos);
    CHECK(vbar(series, cfg).find('*') != std::string::npos);
    CHECK(vbar(series, cfg).find("\033[31m") != std::string::npos);
    CHECK(vbar_braille(series, cfg).find("\033[31m") != std::string::npos);
}

TEST_CASE("不変条件: 高さ設定と出力行数") {
    auto const series = std::vector<double>{1, 2, 3, 4, 5};
    auto const multi = std::vector<std::vector<double>>{series, {5, 4, 3, 2, 1}};
    Config cfg;
    cfg.height = 4.0;

    CHECK(count_lines(plot_braille(series, cfg)) == 4);
    CHECK(count_lines(plot_braille(multi, cfg)) == 4);
    CHECK(count_lines(vbar(series, cfg)) == 4);
    CHECK(count_lines(vbar(multi, cfg)) == 4);
    CHECK(count_lines(vbar_braille(series, cfg)) == 4);
    CHECK(count_lines(vbar_braille(multi, cfg)) == 4);
    CHECK(count_lines(bar(multi, cfg)) == 10);      // 5 カテゴリ x 2 系列
    CHECK(count_lines(bar_block(multi, cfg)) == 10);
}

TEST_CASE("不変条件: 縦グラフは最大値が最上段・最小値が最下段") {
    auto const series = std::vector<double>{1, 4};
    Config cfg;
    cfg.height = 4.0;
    auto const drawing_area = [](std::string const& line) {
        auto const axis_right = line.find("\xe2\x94\xa4");
        auto const axis_cross = line.find("\xe2\x94\xbc");
        auto const axis = std::min(axis_right, axis_cross);
        REQUIRE(axis != std::string::npos);
        return line.substr(axis + 3);
    };
    auto const top_bottom = [&](std::string const& s) {
        auto const first_nl = s.find('\n');
        auto const last_nl = s.rfind('\n');
        REQUIRE(first_nl != std::string::npos);
        REQUIRE(last_nl != std::string::npos);
        return std::pair{s.substr(0, first_nl), s.substr(last_nl + 1)};
    };

    for (std::string const& s : {vbar(series, cfg), vbar_braille(series, cfg)}) {
        auto const [top_line, bottom_line] = top_bottom(s);
        CHECK(top_line.find("4.00") != std::string::npos);
        CHECK(bottom_line.find("1.00") != std::string::npos);
        auto const top = drawing_area(top_line);
        auto const bottom = drawing_area(bottom_line);
        // 最大値 (右のカテゴリ) は最上行、最小値 (左のカテゴリ) は最下行に描画される
        auto const blank_start = [](std::string const& d) {
            return !d.empty() && (d.front() == ' ' || d.starts_with("\xe2\xa0\x80"));
        };
        CHECK(blank_start(top));
        CHECK(!blank_start(bottom));
    }

    auto const pb = plot_braille(series, cfg);
    auto const [pb_top, pb_bottom] = top_bottom(pb);
    CHECK(pb_top.find("4.00") != std::string::npos);
    CHECK(pb_bottom.find("1.00") != std::string::npos);
    CHECK(drawing_area(pb_top).find("\xe2\xa0\x80") == std::string::npos);
    CHECK(drawing_area(pb_bottom).find("\xe2\xa0\x80") == std::string::npos);
}

TEST_CASE("多様なスケール・負値でもクラッシュしない") {
    auto const positive = std::vector<double>{1e-6, 2e-6, 3e-6, 4e-6};
    auto const large = std::vector<double>{1e6, 2e6, 3e6, 4e6};
    auto const mixed = std::vector<double>{-4, 0, 4};
    Config cfg;
    cfg.height = 5.0;
    for (auto const& s : {positive, large, mixed}) {
        CHECK(!plot(s, cfg).empty());
        CHECK(!plot_braille(s, cfg).empty());
        CHECK(!bar(s, cfg).empty());
        CHECK(!bar_block(s, cfg).empty());
        CHECK(!vbar(s, cfg).empty());
        CHECK(!vbar_braille(s, cfg).empty());
    }
}


TEST_CASE("detail::py_round は半整数の近傍を Python の round と同様に丸める") {
    CHECK(detail::py_round(2.5) == 2.0);
    CHECK(detail::py_round(3.5) == 4.0);
    CHECK(detail::py_round(-2.5) == -2.0);
    CHECK(detail::py_round(-3.5) == -4.0);
    CHECK(detail::py_round(2.5 + 1e-13) == 3.0);
    CHECK(detail::py_round(2.5 - 1e-13) == 2.0);
    CHECK(detail::py_round(-2.5 - 1e-13) == -3.0);
}

TEST_CASE("plot: 2^53 を超えるスケールは std::invalid_argument を送出する") {
    Config cfg;
    cfg.height = 10.0;
    CHECK_THROWS_AS(plot(std::vector<double>{1e16, 1e16 + 1.0}, cfg), std::invalid_argument);
    CHECK_THROWS_AS(plot(std::vector<double>{1e16, 1e16 + 2.0}, cfg), std::invalid_argument);
}

TEST_CASE("plot: 大きなオフセットや狭小レンジでもオーバーフローしない") {
    Config cfg;
    cfg.height = 10.0;
    auto const big_offset = plot(std::vector<double>{1e9, 1e9 + 1.0}, cfg);
    CHECK(count_lines(big_offset) == 11);
    auto const narrow = plot(std::vector<double>{1.0, 1.0 + 1e-10}, cfg);
    CHECK(count_lines(narrow) >= 10);
    CHECK(count_lines(narrow) <= 12);
}

TEST_CASE("plot: 1 文字ラベルが Y 軸シンボルに上書きされない") {
    Config cfg;
    cfg.height = 2.0;
    cfg.format = "{:.0f}";
    auto const out = plot(std::vector<double>{1, 2, 3}, cfg);
    auto const first_line = out.substr(0, out.find('\n'));
    CHECK(first_line.find('3') != std::string::npos);

    Config empty_cfg;
    empty_cfg.height = 2.0;
    empty_cfg.format = "";
    auto const empty_out = plot(std::vector<double>{1, 2, 3}, empty_cfg);
    auto const empty_first = empty_out.substr(0, empty_out.find('\n'));
    CHECK(empty_first.starts_with("  \xe2\x94\xa4 "));
}

TEST_CASE("bar / bar_block: 短い棒が大半でも capacity が出力サイズ相応になる") {
    std::vector<double> series(200, 0.0);
    series[0] = 1.0;
    Config cfg;
    cfg.height = 5000.0;
    for (bool const use_color : {false, true}) {
        cfg.colors = use_color ? ColorList{red} : ColorList{};
        for (std::string const& out : {bar(series, cfg), bar_block(series, cfg)}) {
            CHECK(!out.empty());
            CHECK(out.capacity() <= out.size() * 2);
        }
    }
}

TEST_CASE("plot: 色付きでも capacity が出力サイズ相応になる") {
    std::vector<std::vector<double>> series;
    for (int si = 0; si < 2; ++si) {
        std::vector<double> s;
        for (int i = 0; i < 500; ++i) {
            s.push_back(std::sin(i * 0.07 + si * 0.5) * 10.0);
        }
        series.push_back(std::move(s));
    }
    Config cfg;
    cfg.height = 40.0;
    cfg.colors = {red, blue};
    auto const out = plot(series, cfg);
    CHECK(!out.empty());
    CHECK(out.capacity() <= out.size() * 2);
}

TEST_CASE("bar_block: INT_MAX/8 を超える幅は std::invalid_argument を送出する") {
    Config cfg;
    cfg.height = static_cast<double>(std::numeric_limits<int>::max() / 8 + 1);
    CHECK_THROWS_AS(bar_block(std::vector<double>{0.0}, cfg), std::invalid_argument);
    CHECK_THROWS_AS(bar_block(std::vector<double>{1.0}, cfg), std::invalid_argument);
    cfg.height = static_cast<double>(std::numeric_limits<int>::max() / 8);
    CHECK_NOTHROW(bar_block(std::vector<double>{0.0}, cfg));
    CHECK_NOTHROW(bar(std::vector<double>{0.0}, cfg));
}

TEST_CASE("既定の高さ・幅が巨大になるデータは std::invalid_argument を送出する") {
    auto const huge = std::vector<double>{0.0, 1e9};
    Config const default_cfg;
    CHECK_THROWS_AS(plot(huge, default_cfg), std::invalid_argument);
    CHECK_THROWS_AS(vbar(huge, default_cfg), std::invalid_argument);
    CHECK_THROWS_AS(bar(huge, default_cfg), std::invalid_argument);
    CHECK_THROWS_AS(bar_block(huge, default_cfg), std::invalid_argument);

    Config small_cfg;
    small_cfg.height = 5.0;
    CHECK_NOTHROW(plot(huge, small_cfg));
    CHECK_NOTHROW(vbar(huge, small_cfg));
    CHECK_NOTHROW(bar(huge, small_cfg));
    CHECK_NOTHROW(bar_block(huge, small_cfg));
    CHECK_NOTHROW(plot_braille(huge, default_cfg));
    CHECK_NOTHROW(vbar_braille(huge, default_cfg));
}
