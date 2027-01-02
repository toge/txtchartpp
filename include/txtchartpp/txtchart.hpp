/**
 * @file txtchart.hpp
 * @brief asciichartpy 互換の ASCII 折れ線グラフ描画ライブラリ (txtchartpp)
 *
 * @author toge (toge.mail@gmail.com)
 * @date 2026-08-09
 *
 * @copyright Copyright (c) 2026 toge(toge.mail@gmail.com)
 *
 * @details
 * Python の asciichartpy 1.5.25 と同一のアルゴリズムでグラフを描画する。
 * 出力文字列は asciichartpy の plot() とバイト単位で一致する。
 */

#ifndef TXTCHARTPP_TXT_CHART_HPP
#define TXTCHARTPP_TXT_CHART_HPP

/**
 * @brief WASI Minimal モード設定。
 *
 * TXTCHARTPP_WASI_MINIMAL が 1 のとき、ライブラリ内の全ての例外送出
 * (TXTCHARTPP_THROW) が std::abort() に置き換わり、-fno-exceptions でも
 * ビルドできる「例外なしモード」になる。hosted 専用の <format> も使わず
 * std::to_chars ベースの固定書式 ("{:8.2f} " 相当) で Y 軸ラベルを生成する
 * (cfg.format の書式指定は無視される)。コンパイル時評価での不正入力は
 * 従来どおりコンパイルエラーになる。
 * wasm32-wasip1 / wasm32-emscripten は WASI/hosted とみなすため自動では
 * 有効にならず、WASI 上で最小構成を検証する場合は手動で
 * `-DTXTCHARTPP_WASI_MINIMAL=1` を指定する。本ライブラリの WASI 対応は
 * wasi-sdk sysroot を用いた wasm32-wasip1 でのビルドを想定
 * (wasm3, wasmedge 等で実行可能)。
 *
 * 例: clang++ --target=wasm32-wasip1 --sysroot=/opt/wasi-sdk/share/wasi-sysroot
 *       -fno-exceptions -DTXTCHARTPP_WASI_MINIMAL=1 -I include -c src.cpp -o src.o
 */
#if !defined(TXTCHARTPP_WASI_MINIMAL) && defined(__wasm__) && !defined(__wasi__) && !defined(__EMSCRIPTEN__)
#  define TXTCHARTPP_WASI_MINIMAL 1
#endif
#ifndef TXTCHARTPP_WASI_MINIMAL
#  define TXTCHARTPP_WASI_MINIMAL 0
#endif

/**
 * @brief 例外送出の統一マクロ。
 *
 * hosted (既定) では `throw expr` に展開する。TXTCHARTPP_WASI_MINIMAL=1 のときは
 * expr を評価せず `detail::fail()` を呼ぶ。fail() は非 constexpr のため
 * コンパイル時評価では従来どおりコンパイルエラーになり、実行時は std::abort() する。
 * これにより -fno-exceptions でもライブラリ全体がビルドできる。
 */
#if !(TXTCHARTPP_WASI_MINIMAL + 0)
#  include <stdexcept>
#  define TXTCHARTPP_THROW(expr) throw expr
#else
#  include <cstdlib>
namespace txtchart::detail {
[[noreturn]] inline void fail() noexcept { std::abort(); }
} // namespace txtchart::detail
#  define TXTCHARTPP_THROW(expr) ::txtchart::detail::fail()
#endif

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>
#if !(TXTCHARTPP_WASI_MINIMAL + 0)
#  include <format>
#endif

namespace txtchart {

/** @brief ANSI 色コード定数 (asciichartpy のモジュール定数と互換) */
inline constexpr std::string_view black      = "\033[30m";
inline constexpr std::string_view red        = "\033[31m";
inline constexpr std::string_view green      = "\033[32m";
inline constexpr std::string_view yellow     = "\033[33m";
inline constexpr std::string_view blue       = "\033[34m";
inline constexpr std::string_view magenta    = "\033[35m";
inline constexpr std::string_view cyan       = "\033[36m";
inline constexpr std::string_view lightgray  = "\033[37m";
inline constexpr std::string_view default_   = "\033[39m";
inline constexpr std::string_view darkgray   = "\033[90m";
inline constexpr std::string_view lightred   = "\033[91m";
inline constexpr std::string_view lightgreen = "\033[92m";
inline constexpr std::string_view lightyellow = "\033[93m";
inline constexpr std::string_view lightblue  = "\033[94m";
inline constexpr std::string_view lightmagenta = "\033[95m";
inline constexpr std::string_view lightcyan  = "\033[96m";
inline constexpr std::string_view white      = "\033[97m";
inline constexpr std::string_view reset      = "\033[0m";

/** @brief 色コードリスト。文字列はコピーして保持し、string_view 定数からも初期化できる */
struct ColorList : std::vector<std::string> {
    using std::vector<std::string>::vector;
    ColorList() = default;
    ColorList(std::initializer_list<std::string_view> init) {
        reserve(init.size());
        for (auto const c : init) {
            emplace_back(c);
        }
    }
    auto operator=(std::initializer_list<std::string_view> init) -> ColorList& {
        clear();
        reserve(init.size());
        for (auto const c : init) {
            emplace_back(c);
        }
        return *this;
    }
};

/** @brief グラフ描画設定 */
struct Config {
    /** @brief Y 軸の最小値。未設定ならデータの最小値 */
    std::optional<double> min;
    /** @brief Y 軸の最大値。未設定ならデータの最大値 */
    std::optional<double> max;
    /** @brief グラフの高さ (行数)。未設定なら interval (= max - min) */
    std::optional<double> height;
    /** @brief Y 軸ラベルの左マージン (最小 2) */
    int offset = 3;
    /** @brief Y 軸ラベルの書式。std::format の書式文字列 (TXTCHARTPP_WASI_MINIMAL モードでは無視され固定書式になる) */
    std::string format = "{:8.2f} ";
    /**
     * @brief 描画シンボル (asciichartpy の default_symbols と互換)
     * @details
     * [0] cross  [1] right tee  [2] 左端   [3] 右端   [4] 水平
     * [5] 右上折れ  [6] 右下折れ  [7] 左下折れ  [8] 左上折れ  [9] 垂直
     */
    std::array<std::string, 10> symbols = {
        "┼", "┤", "╶", "╴", "─", "╰", "╭", "╮", "╯", "│",
    };
    /** @brief 棒グラフのバー描画シンボル (bar() / bar_block() で使用) */
    std::string bar_symbol = "█";
    /** @brief 系列ごとの ANSI 色コード。空なら色なし (動的生成した色文字列も安全に保持) */
    ColorList colors;
};

namespace detail {

/** @brief 複数系列の非所有ビュー */
using SeriesView = std::span<std::span<double const> const>;

/** @brief vector<vector<double>> から非所有ビュー配列を作る */
[[nodiscard]] inline auto make_series_view(std::vector<std::vector<double>> const& series)
    -> std::vector<std::span<double const>> {
    std::vector<std::span<double const>> views;
    views.reserve(series.size());
    for (auto const& s : series) {
        views.emplace_back(s);
    }
    return views;
}

/** @brief 数値判定。NaN と ±inf なら false */
inline auto is_number(double const n) noexcept -> bool {
    return std::isfinite(n);
}

/**
 * @brief Python の round() と互換の丸め (banker's rounding)
 * @details Python 3 の round() は round-half-to-even。std::round は
 * half-away-from-zero なので、境界値で出力がずれるのを防ぐ。
 */
inline auto py_round(double const x) noexcept -> double {
    double const f = std::floor(x);
    double const fr = x - f;
    if (fr != 0.5) {
        return std::round(x);
    }
    return std::fmod(f, 2.0) != 0.0 ? f + 1.0 : f;
}

/** @brief 全体の最小値/最大値を求める (NaN は無視) */
[[nodiscard]] inline auto min_max(SeriesView const series)
    noexcept -> std::pair<double, double> {
    double minimum = std::numeric_limits<double>::max();
    double maximum = std::numeric_limits<double>::lowest();
    for (auto const& s : series) {
        for (double const v : s) {
            if (!is_number(v)) {
                continue;
            }
            minimum = std::min(minimum, v);
            maximum = std::max(maximum, v);
        }
    }
    return {minimum, maximum};
}

/** @brief Braille セル内のドット位置 (0=左上, 1=左2, 2=左3, 3=左4, 4=右上, 5=右2, 6=右3, 7=右4) → ビット */
constexpr std::array<int, 8> braille_dot_bits = {
    0x01, 0x02, 0x04, 0x40,
    0x08, 0x10, 0x20, 0x80,
};

/** @brief ANSI 色付き文字列を生成する (color が空ならそのまま返す) — BrailleGrid::render で使用 */
[[nodiscard]] inline auto colorize(std::string_view ch, std::string_view color) -> std::string;

/** @brief 1セル=2列×4行のピクセルグリッドでドットを立てる */
struct BrailleGrid {
    int cell_rows = 0;
    int cell_cols = 0;
    std::vector<unsigned char> cells;
    std::vector<std::string_view> cell_colors; // セルごとの色 (空なら色なし)

    BrailleGrid(int const rows, int const cols)
        : cell_rows(rows), cell_cols(cols),
          cells(static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols), 0) {}

    /** @brief ピクセル座標 (px, py) にドットを立てる。範囲外は無視 */
    void set_pixel(int const px, int const py) noexcept {
        if (px < 0 || py < 0 || py >= cell_rows * 4) {
            return;
        }
        int const cx = px / 2;
        if (cx >= cell_cols) {
            return;
        }
        int const cy = py / 4;
        int const dot = (3 - (py % 4)) + (px % 2) * 4; // 左列 0-3, 右列 4-7 (上下反転補正)
        std::size_t const idx = static_cast<std::size_t>(cy) * static_cast<std::size_t>(cell_cols)
            + static_cast<std::size_t>(cx);
        cells[idx] |= static_cast<unsigned char>(braille_dot_bits[static_cast<std::size_t>(dot)]);
    }

    /** @brief ピクセル座標 (px, py) にドットを立てる (色付き) */
    void set_pixel(int const px, int const py, std::string_view const color) {
        if (px < 0 || py < 0 || py >= cell_rows * 4) {
            return;
        }
        int const cx = px / 2;
        if (cx >= cell_cols) {
            return;
        }
        int const cy = py / 4;
        int const dot = (3 - (py % 4)) + (px % 2) * 4;
        std::size_t const idx = static_cast<std::size_t>(cy) * static_cast<std::size_t>(cell_cols)
            + static_cast<std::size_t>(cx);
        cells[idx] |= static_cast<unsigned char>(braille_dot_bits[static_cast<std::size_t>(dot)]);
        if (!color.empty()) {
            if (cell_colors.empty()) {
                cell_colors.assign(cells.size(), std::string_view{});
            }
            cell_colors[idx] = color;
        }
    }

    /** @brief 指定したセル行 (cy) を out へ直接追記する */
    void append_line_to(std::string& out, int const cy) const {
        if (cy < 0 || cy >= cell_rows) {
            return;
        }
        std::size_t const row_start = static_cast<std::size_t>(cy) * static_cast<std::size_t>(cell_cols);
        std::size_t const old_size = out.size();
        if (cell_colors.empty()) {
            out.resize(old_size + static_cast<std::size_t>(cell_cols) * 3);
            char* p = out.data() + old_size;
            for (int cx = 0; cx < cell_cols; ++cx) {
                unsigned char const b = cells[row_start + static_cast<std::size_t>(cx)];
                *p++ = static_cast<char>(0xE2);
                *p++ = static_cast<char>(0xA0 | (b >> 6));
                *p++ = static_cast<char>(0x80 | (b & 0x3F));
            }
            return;
        }
        std::size_t extra = 0;
        for (int cx = 0; cx < cell_cols; ++cx) {
            auto const& c = cell_colors[row_start + static_cast<std::size_t>(cx)];
            if (!c.empty()) {
                extra += c.size() + reset.size();
            }
        }
        out.resize(old_size + static_cast<std::size_t>(cell_cols) * 3 + extra);
        char* p = out.data() + old_size;
        for (int cx = 0; cx < cell_cols; ++cx) {
            std::size_t const idx = row_start + static_cast<std::size_t>(cx);
            unsigned char const b = cells[idx];
            auto const& c = cell_colors[idx];
            bool const colored = !c.empty();
            if (colored) {
                std::memcpy(p, c.data(), c.size());
                p += c.size();
            }
            *p++ = static_cast<char>(0xE2);
            *p++ = static_cast<char>(0xA0 | (b >> 6));
            *p++ = static_cast<char>(0x80 | (b & 0x3F));
            if (colored) {
                std::memcpy(p, reset.data(), reset.size());
                p += reset.size();
            }
        }
    }

    /** @brief 垂直方向 [lo, hi] のピクセル列 px をセル行単位で描画する */
    void fill_vline(int const px, int lo, int hi, std::string_view const color) {
        if (px < 0) {
            return;
        }
        int const cx = px / 2;
        if (cx >= cell_cols) {
            return;
        }
        int const py_limit = cell_rows * 4;
        lo = std::max(lo, 0);
        hi = std::min(hi, py_limit - 1);
        if (lo > hi) {
            return;
        }
        int const col_shift = (px % 2) * 4;
        int const cy_first = lo / 4;
        int const cy_last = hi / 4;
        std::size_t idx = static_cast<std::size_t>(cy_first)
            * static_cast<std::size_t>(cell_cols) + static_cast<std::size_t>(cx);
        bool const colored = !color.empty();
        if (colored && cell_colors.empty()) {
            cell_colors.assign(cells.size(), std::string_view{});
        }
        static constexpr unsigned char full_masks[2] = {0x47, 0xB8};
        for (int cy = cy_first; cy <= cy_last; ++cy) {
            int const py_low = (cy == cy_first) ? lo : cy * 4;
            int const py_high = (cy == cy_last) ? hi : cy * 4 + 3;
            unsigned char mask;
            if (py_low == cy * 4 && py_high == cy * 4 + 3) {
                mask = full_masks[px % 2];
            } else {
                mask = 0;
                for (int py = py_low; py <= py_high; ++py) {
                    int const dot = (3 - (py % 4)) + col_shift;
                    mask |= static_cast<unsigned char>(
                        braille_dot_bits[static_cast<std::size_t>(dot)]);
                }
            }
            cells[idx] |= mask;
            if (colored) {
                cell_colors[idx] = color;
            }
            idx += static_cast<std::size_t>(cell_cols);
        }
    }

    /** @brief 指定したセル行 (cy) を UTF-8 の Braille 文字列に組み立てる */
    [[nodiscard]] auto render_line(int const cy) const -> std::string {
        std::string out;
        out.reserve(static_cast<std::size_t>(cell_cols) * 3);
        append_line_to(out, cy);
        return out;
    }

    /** @brief セルグリッドを UTF-8 の Braille 文字列に組み立てる (上から下) */
    [[nodiscard]] auto render() const -> std::string {
        std::string out;
        for (int cy = cell_rows - 1; cy >= 0; --cy) {
            if (cy != cell_rows - 1) {
                out += '\n';
            }
            append_line_to(out, cy);
        }
        return out;
    }
};

/** @brief 全系列の最大長 (NaN を問わず) */
[[nodiscard]] inline auto max_categories(SeriesView const series) noexcept -> std::size_t {
    std::size_t n = 0;
    for (auto const& s : series) {
        n = std::max(n, s.size());
    }
    return n;
}

/** @brief Y 軸ラベルの書式適用
 * hosted では既定書式 "{:8.2f} " のみ std::to_chars (fixed, 小数 2 桁) の
 * 高速パスを使い、それ以外の書式は std::vformat で適用する。
 * WASI_MINIMAL モードでは <format> を使えないため、書式指定を無視して
 * 同様の std::to_chars 固定書式で生成する。
 */
[[nodiscard]] inline auto format_label(std::string const& format, double const v) -> std::string {
#if !(TXTCHARTPP_WASI_MINIMAL + 0)
    if (format != "{:8.2f} " || !is_number(v)) {
        return std::vformat(format, std::make_format_args(v));
    }
#else
    (void)format;
#endif
    char buf[320];
    auto const res = std::to_chars(buf, buf + sizeof(buf), v, std::chars_format::fixed, 2);
    if (res.ec != std::errc{}) {
#if !(TXTCHARTPP_WASI_MINIMAL + 0)
        return std::vformat(format, std::make_format_args(v));
#else
        // 巨大値などでバッファに入らない場合は既定幅の空欄で代替
        return std::string(9, ' ');
#endif
    }
    std::size_t const len = static_cast<std::size_t>(res.ptr - buf);
    std::size_t constexpr width = 8;  // 既定書式 "{:8.2f} " 相当の右寄せ幅
    std::string s;
    s.reserve((len < width ? width : len) + 1);
    if (len < width) {
        s.append(width - len, ' ');
    }
    s.append(buf, len);
    s.push_back(' ');
    return s;
}

/** @brief 事前フォーマットしたラベル・最大幅・各データ点の棒の長さ */
struct FormattedLabels {
    std::vector<std::string> labels;
    std::vector<int> lengths;
    std::size_t max_width = 0;
};

/** @brief 全データ点のラベルを事前にフォーマットし、最大幅と棒の長さを返す */
template <class LengthFn>
[[nodiscard]] inline auto format_labels(SeriesView const series, std::size_t const categories,
                                        std::string const& format, LengthFn&& length_fn)
    -> FormattedLabels {
    FormattedLabels result;
    result.labels.resize(categories * series.size());
    result.lengths.assign(categories * series.size(), 0);
    for (std::size_t c = 0; c < categories; ++c) {
        for (std::size_t si = 0; si < series.size(); ++si) {
            auto const& s = series[si];
            if (c < s.size() && is_number(s[c])) {
                std::size_t const idx = c * series.size() + si;
                result.labels[idx] = format_label(format, s[c]);
                result.max_width = std::max(result.max_width, result.labels[idx].size());
                result.lengths[idx] = length_fn(s[c], si);
            }
        }
    }
    return result;
}

/** @brief Y 軸ラベル用オフセットの下限を保証する */
[[nodiscard]] inline auto effective_offset(int const offset) noexcept -> int {
    return offset < 2 ? 2 : offset;
}

/** @brief 行数・幅などの描画寸法が非負・有限・整数範囲内であることを検証する */
inline void validate_dimension(double const value, char const* const message,
                               double const max_dimension =
                                   static_cast<double>(std::numeric_limits<int>::max() / 4)) {
    (void)message;
    if (!is_number(value) || value < 0.0 || value > max_dimension) {
        TXTCHARTPP_THROW(std::invalid_argument(message));
    }
}

/** @brief Config の異常値を検証する (非有限の min/max/height、0 以下の height) */
inline void validate_config(Config const& cfg) {
    if (cfg.min && !is_number(*cfg.min)) {
        TXTCHARTPP_THROW(std::invalid_argument("The min value must be finite."));
    }
    if (cfg.max && !is_number(*cfg.max)) {
        TXTCHARTPP_THROW(std::invalid_argument("The max value must be finite."));
    }
    if (cfg.height && *cfg.height <= 0.0) {
        TXTCHARTPP_THROW(std::invalid_argument("The height must be a positive finite number within range."));
    }
    if (cfg.height) {
        validate_dimension(*cfg.height, "The height must be a positive finite number within range.");
    }
}

/** @brief 最小/最大/interval を計算する (異常値や min>max なら例外) */
inline auto resolve_min_max(double const data_min, double const data_max, Config const& cfg)
    -> std::tuple<double, double, double> {
    validate_config(cfg);
    double const minimum = cfg.min.value_or(data_min);
    double const maximum = cfg.max.value_or(data_max);
    if (minimum > maximum) {
        TXTCHARTPP_THROW(std::invalid_argument("The min value cannot exceed the max value."));
    }
    return {minimum, maximum, maximum - minimum};
}

/** @brief ANSI 色付き文字列を生成する (color が空ならそのまま返す) */
[[nodiscard]] inline auto colorize(std::string_view ch, std::string_view color) -> std::string {
    if (color.empty()) {
        return std::string(ch);
    }
    std::string out;
    out.reserve(color.size() + ch.size() + reset.size());
    out.append(color);
    out.append(ch);
    out.append(reset);
    return out;
}

/** @brief 繰り返しバー描画用の最大反復数 */
constexpr std::size_t bar_repeat_cap = 256;

/** @brief バーシンボルを repeats 個繰り返したバッファを作る */
[[nodiscard]] inline auto make_bar_buffer(std::string_view const symbol, std::size_t const repeats)
    -> std::string {
    std::string buf;
    if (symbol.empty() || repeats == 0) {
        return buf;
    }
    buf.reserve(symbol.size() * repeats);
    for (std::size_t i = 0; i < repeats; ++i) {
        buf.append(symbol);
    }
    return buf;
}

/** @brief バッファからバーシンボルを count 個分直接追記する */
inline void append_repeated_bar(std::string& out, std::string const& bar_buf,
                                std::string_view const symbol, std::size_t const count,
                                std::size_t const buffer_repeats) {
    std::size_t const sym_len = symbol.size();
    if (sym_len == 0 || buffer_repeats == 0) {
        return;
    }
    std::size_t remaining = count;
    while (remaining > 0) {
        std::size_t const take = std::min(remaining, buffer_repeats);
        out.append(bar_buf.data(), take * sym_len);
        remaining -= take;
    }
}

} // namespace detail

/**
 * @brief 複数系列を ASCII グラフに描画する
 * @param series 系列のリスト (系列ごとに値の列)
 * @param cfg    描画設定
 * @return グラフ文字列 (asciichartpy の plot() と同一出力)
 * @throws std::invalid_argument min が max より大きい場合
 */
[[nodiscard]] inline auto plot(std::span<std::span<double const> const> const series, Config const& cfg = {})
    -> std::string {
    if (series.empty()) {
        return {};
    }

    // シンボル定義 (asciichartpy の default_symbols と同一)
    // [0]=cross [1]=right tee [2]=左向き [3]=右向き [4]=水平
    // [5]=下がり [6]=上がり [7]=上 [8]=下 [9]=垂直
    auto const& symbols = cfg.symbols;

    // NaN を無視した全体の最小/最大 (最小 > 最大もしくは全 NaN なら空文字列)
    auto const [data_min, data_max] = detail::min_max(series);
    if (data_min > data_max) {
        return {};
    }

    auto const [minimum, maximum, interval] = detail::resolve_min_max(data_min, data_max, cfg);
    int const offset = detail::effective_offset(cfg.offset);
    double const height = cfg.height.value_or(interval);
    detail::validate_dimension(height, "The effective height must be finite and within range.");
    double const ratio = interval > 0.0 ? height / interval : 1.0;

    double const scaled_min = minimum * ratio;
    double const scaled_max = maximum * ratio;
    constexpr double max_exact = 9007199254740992.0; // 2^53
    if (!detail::is_number(scaled_min) || !detail::is_number(scaled_max) ||
        std::abs(scaled_min) > max_exact || std::abs(scaled_max) > max_exact) {
        TXTCHARTPP_THROW(std::invalid_argument("The chart range is too large for exact scaling."));
    }
    double const anchor = std::floor(scaled_min);
    double const d_rows = std::ceil(scaled_max) - anchor;
    detail::validate_dimension(d_rows, "The chart height/range overflows.");
    int const rows = static_cast<int>(d_rows);

    auto const clamp = [minimum, maximum](double const n) -> double {
        return std::min(std::max(n, minimum), maximum);
    };
    auto const scaled = [ratio, anchor, d_rows, &clamp](double const y) -> int {
        double const row = detail::py_round(clamp(y) * ratio) - anchor;
        return static_cast<int>(std::clamp(row, 0.0, d_rows));
    };

    // プロット領域はフラットなセル配列で持つ (シンボル番号 2..9、空セルは 0xFF)
    std::size_t max_len = 0;
    for (auto const& s : series) {
        max_len = std::max(max_len, s.size());
    }
    std::size_t const plot_cols = max_len > 0 ? max_len - 1 : 0;
    std::size_t const total_rows = static_cast<std::size_t>(rows) + 1;
    constexpr unsigned char empty_cell = 0xFF;
    std::vector<unsigned char> cells(total_rows * plot_cols, empty_cell);
    bool const use_colors = !cfg.colors.empty();
    std::vector<std::string_view> cell_colors;
    if (use_colors) {
        cell_colors.assign(total_rows * plot_cols, std::string_view{});
    }
    std::size_t drawn_count = 0;
    std::size_t drawn_bytes = 0;
    auto const symbol_cell_bytes = [&](unsigned char const symbol_idx,
                                       std::string_view const color) -> std::size_t {
        std::size_t bytes = symbols[symbol_idx].size();
        if (use_colors && !color.empty()) {
            bytes += color.size() + reset.size();
        }
        return bytes;
    };
    auto const set_cell = [&](int const row, std::size_t const col,
                              unsigned char const symbol_idx, std::string_view const color) {
        std::size_t const idx = static_cast<std::size_t>(row) * plot_cols + col;
        if (cells[idx] != empty_cell) {
            std::string_view const old_color = use_colors ? cell_colors[idx] : std::string_view{};
            drawn_bytes -= symbol_cell_bytes(cells[idx], old_color);
            --drawn_count;
        }
        cells[idx] = symbol_idx;
        if (use_colors) {
            cell_colors[idx] = color;
        }
        drawn_bytes += symbol_cell_bytes(symbol_idx, color);
        ++drawn_count;
    };

    // 最初の値は Y 軸上に印を付ける
    int first_point_row = -1;
    if (!series[0].empty()) {
        double const d0 = series[0][0];
        if (detail::is_number(d0)) {
            first_point_row = rows - scaled(d0);
        }
    }

    // 各系列を描画
    for (std::size_t i = 0; i < series.size(); ++i) {
        std::string_view const color = cfg.colors.empty() ? std::string_view{}
                                                          : cfg.colors[i % cfg.colors.size()];

        auto const& s = series[i];
        for (std::size_t x = 0; x + 1 < s.size(); ++x) {
            double const v0 = s[x];
            double const v1 = s[x + 1];

            if (!detail::is_number(v0) && !detail::is_number(v1)) {
                continue;
            }
            if (!detail::is_number(v0)) {
                set_cell(rows - scaled(v1), x, 2, color);
                continue;
            }
            if (!detail::is_number(v1)) {
                set_cell(rows - scaled(v0), x, 3, color);
                continue;
            }

            int const y0 = scaled(v0);
            int const y1 = scaled(v1);

            if (y0 == y1) {
                set_cell(rows - y0, x, 4, color);
                continue;
            }

            set_cell(rows - y1, x, static_cast<unsigned char>(y0 > y1 ? 5 : 6), color);
            set_cell(rows - y0, x, static_cast<unsigned char>(y0 > y1 ? 7 : 8), color);

            int const start = std::min(y0, y1) + 1;
            int const end_y = std::max(y0, y1);
            for (int y = start; y < end_y; ++y) {
                set_cell(rows - y, x, 9, color);
            }
        }
    }

    // 各行を直接組み立て、末尾の空白を除去する
    std::string out;
    {
        std::size_t const blank_cells = total_rows * plot_cols - drawn_count;
        std::size_t const estimated = total_rows * (static_cast<std::size_t>(offset) + 16)
            + blank_cells + drawn_bytes;
        out.reserve(estimated);
    }
    for (int r = 0; r <= rows; ++r) {
        if (r != 0) {
            out += '\n';
        }
        std::size_t const row_start = out.size();
        double const label_value = maximum
            - (static_cast<double>(r) * interval / (rows != 0 ? rows : 1));
        std::string const label = detail::format_label(cfg.format, label_value);
        int const max_col = std::max(offset - 2, 0);
        int const col = std::clamp(offset - static_cast<int>(label.size()), 0, max_col);
        if (!label.empty()) {
            out.append(static_cast<std::size_t>(col), ' ');
            out.append(label);
            int const between = offset - col - 2;
            if (between > 0) {
                out.append(static_cast<std::size_t>(between), ' ');
            }
        } else {
            out.append(static_cast<std::size_t>(offset - 1), ' ');
        }
        bool const is_zero_row = (anchor + static_cast<double>(r) == 0.0);
        bool const is_first_point = (r == first_point_row);
        out.append((is_zero_row || is_first_point) ? symbols[0] : symbols[1]);

        std::size_t const row_base = static_cast<std::size_t>(r) * plot_cols;
        std::size_t last = plot_cols;
        while (last > 0 && cells[row_base + last - 1] == empty_cell) {
            --last;
        }
        for (std::size_t x = 0; x < last; ++x) {
            std::size_t const idx = row_base + x;
            unsigned char const cell = cells[idx];
            if (cell == empty_cell) {
                out += ' ';
                continue;
            }
            bool const colored = use_colors && !cell_colors[idx].empty();
            if (colored) {
                out.append(cell_colors[idx]);
            }
            out.append(symbols[cell]);
            if (colored) {
                out.append(reset);
            }
        }
        while (out.size() > row_start && out.back() == ' ') {
            out.pop_back();
        }
    }
    return out;
}

/** @brief 複数系列 (vector) を plot に描画する */
[[nodiscard]] inline auto plot(std::vector<std::vector<double>> const& series, Config const& cfg = {})
    -> std::string {
    auto const views = detail::make_series_view(series);
    return plot(std::span<std::span<double const> const>{views}, cfg);
}

/**
 * @brief 単一系列を ASCII グラフに描画する
 * @param series 値の列 (NaN で欠損を表せる)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
/** @brief 単一系列 (span) を plot に描画する */
[[nodiscard]] inline auto plot(std::span<double const> series, Config const& cfg = {})
    -> std::string {
    std::array<std::span<double const>, 1> views{series};
    return plot(std::span<std::span<double const> const>{views}, cfg);
}

/** @brief 単一系列 (初期化子リスト) を plot に描画する */
[[nodiscard]] inline auto plot(std::initializer_list<double> series, Config const& cfg = {})
    -> std::string {
    return plot(std::span<double const>{series.begin(), series.size()}, cfg);
}

/**
 * @brief 複数系列を Braille 文字で描画する
 * @details
 * Braille 文字は 1 文字あたり 2列×4行のドットを持ち、ASCII 版より高解像度。
 * 系列の各点をピクセル座標に写像し、隣接点を直線で結ぶ。
 * @param series 系列のリスト (NaN はスキップされる)
 * @param cfg    描画設定 (min/max/height/offset/format/symbols を使用)
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
[[nodiscard]] inline auto plot_braille(std::span<std::span<double const> const> const series, Config const& cfg = {})
    -> std::string {
    if (series.empty()) {
        return {};
    }

    // NaN を無視した全体の最小/最大 (最小 > 最大もしくは全 NaN なら空文字列)
    auto const [data_min, data_max] = detail::min_max(series);
    if (data_min > data_max) {
        return {};
    }

    auto const [minimum, maximum, interval] = detail::resolve_min_max(data_min, data_max, cfg);

    // 高さはセル行数。各セルが 4 ピクセル行に相当する
    double const cell_height = cfg.height.value_or(10.0);
    detail::validate_dimension(cell_height, "The effective height must be finite and within range.");
    int const cell_rows = std::max(static_cast<int>(std::lround(cell_height)), 1);
    int const px_rows = cell_rows * 4;

    // 幅は最長系列の長さ。各データ点が 1 ピクセル列 = 0.5 セル
    std::size_t const max_len = detail::max_categories(series);
    if (max_len == 0) {
        return {};
    }
    int const cell_cols = static_cast<int>((max_len + 1) / 2);

    auto const clamp = [minimum, maximum](double const n) -> double {
        return std::min(std::max(n, minimum), maximum);
    };
    // 値 → ピクセル行 (0 = 最小値(画面最下部), px_rows-1 = 最大値(画面最上部))
    auto const scaled = [&](double const v) -> int {
        if (interval <= 0.0) {
            return (px_rows - 1) / 2;
        }
        double const p = detail::py_round((clamp(v) - minimum) / interval * (px_rows - 1));
        return static_cast<int>(p);
    };

    detail::BrailleGrid grid{cell_rows, cell_cols};

    for (std::size_t si = 0; si < series.size(); ++si) {
        auto const& s = series[si];
        std::string_view const color = cfg.colors.empty() ? std::string_view{}
                                                          : cfg.colors[si % cfg.colors.size()];
        // 点と線分を 1 パスで描画 (NaN はスキップ)
        int y = (s.size() > 0 && detail::is_number(s[0])) ? scaled(s[0]) : -1;
        for (std::size_t i = 0; i < s.size(); ++i) {
            int const next_y = (i + 1 < s.size() && detail::is_number(s[i + 1]))
                ? scaled(s[i + 1]) : -1;
            if (y >= 0) {
                if (next_y >= 0) {
                    int const lo = std::min(y, next_y);
                    int const hi = std::max(y, next_y);
                    grid.fill_vline(static_cast<int>(i), lo, hi, color);
                } else {
                    grid.fill_vline(static_cast<int>(i), y, y, color);
                }
            }
            y = next_y;
        }
    }

    // Y 軸ラベルと軸シンボル
    int const offset = detail::effective_offset(cfg.offset);
    auto const& symbols = cfg.symbols;

    // ゼロラインの計算
    int zero_line = -1;
    if (minimum <= 0.0 && maximum >= 0.0) {
        int const py_zero = scaled(0.0);
        zero_line = cell_rows - 1 - py_zero / 4;
    }

    std::string out;
    std::size_t const cell_bytes = 3 + (cfg.colors.empty() ? 0 : 16);
    out.reserve(static_cast<std::size_t>(cell_rows) *
        (static_cast<std::size_t>(offset) + 16 + static_cast<std::size_t>(cell_cols) * cell_bytes));
    for (int i = 0; i < cell_rows; ++i) {
        double const label_value = (cell_rows > 1)
            ? maximum - (i * interval / (cell_rows - 1))
            : maximum;
        std::string const label = detail::format_label(cfg.format, label_value);

        if (i != 0) {
            out += '\n';
        }
        int const col = std::max(offset - static_cast<int>(label.size()), 0);
        out.append(static_cast<std::size_t>(col), ' ');
        out.append(label);
        out.append((i == zero_line) ? symbols[0] : symbols[1]);
        grid.append_line_to(out, cell_rows - 1 - i);
    }
    return out;
}

/** @brief 複数系列 (vector) を plot_braille に描画する */
[[nodiscard]] inline auto plot_braille(std::vector<std::vector<double>> const& series, Config const& cfg = {})
    -> std::string {
    auto const views = detail::make_series_view(series);
    return plot_braille(std::span<std::span<double const> const>{views}, cfg);
}

/**
 * @brief 複数系列を水平棒グラフに描画する (ASCII)
 * @details
 * 各値をゼロラインから右方向に延ばした棒で表現する。値が大きいほど棒が長い。
 * 行の先頭に値ラベルを表示し、その後に棒を描画する。
 * 系列が複数の場合、カテゴリごとに系列分の行を縦に積み重ねて並べる。
 * @param series 系列のリスト (系列ごとに値の列)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
[[nodiscard]] inline auto bar(std::span<std::span<double const> const> const series, Config const& cfg = {})
    -> std::string {
    if (series.empty()) {
        return {};
    }

    // NaN を無視した全体の最小/最大
    auto const [data_min, data_max] = detail::min_max(series);
    if (data_min > data_max) {
        return {};
    }

    auto const [minimum, maximum, interval] = detail::resolve_min_max(data_min, data_max, cfg);

    // カテゴリ数 (全系列の最大長)
    std::size_t const categories = detail::max_categories(series);

    // バーの長さ (文字数)。ゼロを基準に絶対値を最大長へ比例配分する。
    // 範囲外はクランプし、負値は絶対値の長さで描画する (符号はラベルで示す)。
    double const max_abs = std::max(std::abs(minimum), std::abs(maximum));
    double const max_width = cfg.height.value_or(std::max(max_abs, 1.0));
    detail::validate_dimension(max_width, "The effective bar width must be finite and within range.");
    std::vector<std::size_t> color_extras;
    if (!cfg.colors.empty()) {
        color_extras.assign(series.size(), 0);
        for (std::size_t si = 0; si < series.size(); ++si) {
            auto const color = cfg.colors[si % cfg.colors.size()];
            if (!color.empty()) {
                color_extras[si] = color.size() + reset.size();
            }
        }
    }
    std::size_t const symbol_bytes = cfg.bar_symbol.size();
    bool const has_symbol = !cfg.bar_symbol.empty();
    bool const has_colors = !cfg.colors.empty();
    std::size_t total_bar_bytes = 0;
    std::size_t max_repeat = 0;
    auto const bar_len = [&](double const v, std::size_t const si) -> int {
        if (max_abs <= 0.0 || max_width <= 0.0) {
            return 0;
        }
        auto const cv = std::min(std::max(v, minimum), maximum);
        int const len = static_cast<int>(detail::py_round(std::abs(cv) / max_abs * max_width));
        if (len > 0 && has_symbol) {
            auto const ulen = static_cast<std::size_t>(len);
            max_repeat = std::max(max_repeat, ulen);
            total_bar_bytes += ulen * symbol_bytes;
            if (has_colors) {
                total_bar_bytes += color_extras[si];
            }
        }
        return len;
    };

    // ラベルと棒の長さを 1 回の走査で求める
    auto const formatted = detail::format_labels(series, categories, cfg.format, bar_len);
    auto const& labels = formatted.labels;
    auto const& lengths = formatted.lengths;
    std::size_t const label_width = formatted.max_width
        + static_cast<std::size_t>(detail::effective_offset(cfg.offset));

    // カテゴリごとに系列分の行を積み重ねる
    std::string out;
    {
        std::size_t const total_rows = categories * series.size();
        std::size_t const estimated = total_rows * label_width
            + (total_rows > 0 ? total_rows - 1 : 0) + total_bar_bytes;
        out.reserve(estimated);
    }
    std::size_t const bar_buf_repeats = std::min(max_repeat, detail::bar_repeat_cap);
    std::string const bar_buf = detail::make_bar_buffer(cfg.bar_symbol, bar_buf_repeats);
    bool first = true;
    for (std::size_t c = 0; c < categories; ++c) {
        for (std::size_t si = 0; si < series.size(); ++si) {
            if (!first) {
                out += '\n';
            }
            first = false;
            auto const& s = series[si];
            double const v = (c < s.size()) ? s[c] : std::numeric_limits<double>::quiet_NaN();
            if (detail::is_number(v)) {
                std::string const& label = labels[c * series.size() + si];
                out.append(label_width - label.size(), ' ');
                out.append(label);
                int const len = lengths[c * series.size() + si];
                if (len > 0 && has_symbol) {
                    std::string_view const color = cfg.colors.empty() ? std::string_view{}
                                                                      : cfg.colors[si % cfg.colors.size()];
                    if (!color.empty()) {
                        out.append(color);
                    }
                    detail::append_repeated_bar(out, bar_buf, cfg.bar_symbol,
                                                static_cast<std::size_t>(len), bar_buf_repeats);
                    if (!color.empty()) {
                        out.append(reset);
                    }
                }
            } else {
                out.append(label_width, ' ');
            }
        }
    }
    return out;
}

/** @brief 複数系列 (vector) を bar に描画する */
[[nodiscard]] inline auto bar(std::vector<std::vector<double>> const& series, Config const& cfg = {})
    -> std::string {
    auto const views = detail::make_series_view(series);
    return bar(std::span<std::span<double const> const>{views}, cfg);
}

/**
 * @brief 単一系列を水平棒グラフに描画する (ASCII)
 * @param series 値の列 (NaN で欠損を表せる)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
/** @brief 単一系列 (span) を bar に描画する */
[[nodiscard]] inline auto bar(std::span<double const> series, Config const& cfg = {})
    -> std::string {
    std::array<std::span<double const>, 1> views{series};
    return bar(std::span<std::span<double const> const>{views}, cfg);
}

/** @brief 単一系列 (初期化子リスト) を bar に描画する */
[[nodiscard]] inline auto bar(std::initializer_list<double> series, Config const& cfg = {})
    -> std::string {
    return bar(std::span<double const>{series.begin(), series.size()}, cfg);
}

/**
 * @brief 複数系列を水平棒グラフに描画する (ブロック要素 1/8 セル解像度)
 * @details
 * 各値をブロック要素で右方向に延ばした棒で表現する。
 * Unicode のブロック要素 (U+258F..U+2588) は 1 セルを 8 段階に分割できるため、
 * 半分セル解像度 (旧 bar_braille) より 4 倍細かい長さ表現が可能。
 * 行の先頭に値ラベルを表示し、その後に棒を描画する。
 * 系列が複数の場合、カテゴリごとに系列分の行を縦に積み重ねて並べる。
 * @param series 系列のリスト (NaN はスキップされる)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
[[nodiscard]] inline auto bar_block(std::span<std::span<double const> const> const series, Config const& cfg = {})
    -> std::string {
    if (series.empty()) {
        return {};
    }

    // NaN を無視した全体の最小/最大
    auto const [data_min, data_max] = detail::min_max(series);
    if (data_min > data_max) {
        return {};
    }

    auto const [minimum, maximum, interval] = detail::resolve_min_max(data_min, data_max, cfg);

    // カテゴリ数 (全系列の最大長)
    std::size_t const categories = detail::max_categories(series);

    // バーの長さ (1/8 セル単位)。ブロック要素 (U+258F..U+2588) は 1 セルを 8 段階に分割できる。
    // ゼロを基準に絶対値を最大長へ比例配分し、範囲外はクランプする。
    static constexpr std::array<std::string_view, 8> eighth_blocks = {
        "▏", "▎", "▍", "▌", "▋", "▊", "▉", "█",
    };
    double const max_abs = std::max(std::abs(minimum), std::abs(maximum));
    double const max_width = cfg.height.value_or(std::max(max_abs, 1.0));
    detail::validate_dimension(max_width, "The effective bar width must be finite and within range.",
        static_cast<double>(std::numeric_limits<int>::max() / 8));
    std::vector<std::size_t> color_extras;
    if (!cfg.colors.empty()) {
        color_extras.assign(series.size(), 0);
        for (std::size_t si = 0; si < series.size(); ++si) {
            auto const color = cfg.colors[si % cfg.colors.size()];
            if (!color.empty()) {
                color_extras[si] = color.size() + reset.size();
            }
        }
    }
    std::array<std::size_t, 8> rem_bytes{};
    for (std::size_t i = 1; i < rem_bytes.size(); ++i) {
        rem_bytes[i] = eighth_blocks[i - 1].size();
    }
    std::size_t const symbol_bytes = cfg.bar_symbol.size();
    bool const has_symbol = !cfg.bar_symbol.empty();
    bool const has_colors = !cfg.colors.empty();
    std::size_t total_bar_bytes = 0;
    std::size_t max_repeat = 0;
    auto const eighth_len = [&](double const v, std::size_t const si) -> int {
        if (max_abs <= 0.0 || max_width <= 0.0) {
            return 0;
        }
        auto const cv = std::min(std::max(v, minimum), maximum);
        int const len = static_cast<int>(detail::py_round(std::abs(cv) / max_abs * max_width * 8.0));
        if (len > 0) {
            auto const ulen = static_cast<unsigned>(len);
            std::size_t const full = ulen / 8;
            std::size_t const rem = ulen % 8;
            if (full > 0 && has_symbol) {
                max_repeat = std::max(max_repeat, full);
            }
            total_bar_bytes += full * symbol_bytes + rem_bytes[rem];
            if (has_colors && (has_symbol || rem > 0)) {
                total_bar_bytes += color_extras[si];
            }
        }
        return len;
    };

    // ラベルと棒の長さを 1 回の走査で求める
    auto const formatted = detail::format_labels(series, categories, cfg.format, eighth_len);
    auto const& labels = formatted.labels;
    auto const& lengths = formatted.lengths;
    std::size_t const label_width = formatted.max_width
        + static_cast<std::size_t>(detail::effective_offset(cfg.offset));

    // カテゴリごとに系列分の行を積み重ねる
    std::string out;
    {
        std::size_t const total_rows = categories * series.size();
        std::size_t const estimated = total_rows * label_width
            + (total_rows > 0 ? total_rows - 1 : 0) + total_bar_bytes;
        out.reserve(estimated);
    }
    std::size_t const bar_buf_repeats = std::min(max_repeat, detail::bar_repeat_cap);
    std::string const bar_buf = detail::make_bar_buffer(cfg.bar_symbol, bar_buf_repeats);
    bool first = true;
    for (std::size_t c = 0; c < categories; ++c) {
        for (std::size_t si = 0; si < series.size(); ++si) {
            if (!first) {
                out += '\n';
            }
            first = false;
            auto const& s = series[si];
            double const v = (c < s.size()) ? s[c] : std::numeric_limits<double>::quiet_NaN();
            if (detail::is_number(v)) {
                std::string const& label = labels[c * series.size() + si];
                out.append(label_width - label.size(), ' ');
                out.append(label);
                int const len = lengths[c * series.size() + si];
                auto const ulen = static_cast<unsigned>(len);
                std::size_t const full = ulen / 8;
                std::size_t const rem = ulen % 8;
                bool const has_bar = (full > 0 && has_symbol) || rem > 0;
                if (has_bar) {
                    std::string_view const color = cfg.colors.empty() ? std::string_view{}
                                                                      : cfg.colors[si % cfg.colors.size()];
                    if (!color.empty()) {
                        out.append(color);
                    }
                    if (full > 0 && has_symbol) {
                        detail::append_repeated_bar(out, bar_buf, cfg.bar_symbol, full,
                                                    bar_buf_repeats);
                    }
                    if (rem > 0) {
                        out.append(eighth_blocks[rem - 1]);
                    }
                    if (!color.empty()) {
                        out.append(reset);
                    }
                }
            } else {
                out.append(label_width, ' ');
            }
        }
    }
    return out;
}

/** @brief 複数系列 (vector) を bar_block に描画する */
[[nodiscard]] inline auto bar_block(std::vector<std::vector<double>> const& series, Config const& cfg = {})
    -> std::string {
    auto const views = detail::make_series_view(series);
    return bar_block(std::span<std::span<double const> const>{views}, cfg);
}

/**
 * @brief 単一系列を水平棒グラフに描画する (ブロック要素 1/8 セル解像度)
 * @param series 値の列 (NaN で欠損を表せる)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
/** @brief 単一系列 (span) を bar_block に描画する */
[[nodiscard]] inline auto bar_block(std::span<double const> series, Config const& cfg = {})
    -> std::string {
    std::array<std::span<double const>, 1> views{series};
    return bar_block(std::span<std::span<double const> const>{views}, cfg);
}

/** @brief 単一系列 (初期化子リスト) を bar_block に描画する */
[[nodiscard]] inline auto bar_block(std::initializer_list<double> series, Config const& cfg = {})
    -> std::string {
    return bar_block(std::span<double const>{series.begin(), series.size()}, cfg);
}

/**
 * @brief 複数系列を垂直棒グラフに描画する (ASCII)
 * @details
 * 各値をゼロラインから上方向に延ばした棒で表現する。
 * 値が大きいほど棒が高く、負の値はゼロラインから下方向に伸びる。
 * 系列が複数の場合、カテゴリごとに系列分の棒を横に並べる。
 * @param series 系列のリスト (系列ごとに値の列)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
[[nodiscard]] inline auto vbar(std::span<std::span<double const> const> const series, Config const& cfg = {})
    -> std::string {
    if (series.empty()) {
        return {};
    }

    // NaN を無視した全体の最小/最大
    auto const [data_min, data_max] = detail::min_max(series);
    if (data_min > data_max) {
        return {};
    }

    auto const [minimum, maximum, interval] = detail::resolve_min_max(data_min, data_max, cfg);

    // 行数
    double const height = cfg.height.value_or(interval);
    detail::validate_dimension(height, "The effective height must be finite and within range.");
    int const rows = static_cast<int>(std::max(height, 1.0));
    // 値 → 行位置 (0 = 最大値, rows-1 = 最小値)。範囲外はクランプする (plot() と同様)
    auto const scaled = [&](double const v) -> int {
        if (interval <= 0.0) {
            return (rows - 1) / 2;
        }
        auto const cv = std::min(std::max(v, minimum), maximum);
        return static_cast<int>(detail::py_round((maximum - cv) / interval * (rows - 1)));
    };
    // ゼロラインの行位置 (区間外の場合は -1)。棒のベースラインは 0 が区間外なら
    // 正の範囲では最下行、負の範囲では最上行に置く。
    bool const has_zero = minimum <= 0.0 && maximum >= 0.0;
    int const zero_y = has_zero ? scaled(0.0) : -1;
    int const baseline_y = has_zero ? zero_y : (minimum > 0.0 ? rows - 1 : 0);

    // カテゴリ数 (全系列の最大長)
    std::size_t const categories = detail::max_categories(series);

    // 出力を組み立てる (上から下)
    std::string out;
    {
        std::size_t const axis_bytes = static_cast<std::size_t>(detail::effective_offset(cfg.offset)) + 24;
        std::size_t const bar_bytes = cfg.bar_symbol.size() + (cfg.colors.empty() ? 0 : 16) + 1;
        out.reserve(static_cast<std::size_t>(rows) *
            (axis_bytes + categories * series.size() * bar_bytes));
    }
    // 各セルの描画行範囲と系列ごとの色付きバー文字列を事前計算する
    struct BarRange { int lo; int hi; };
    std::vector<BarRange> ranges(categories * series.size(), BarRange{1, 0});
    for (std::size_t c = 0; c < categories; ++c) {
        for (std::size_t si = 0; si < series.size(); ++si) {
            auto const& s = series[si];
            if (c < s.size() && detail::is_number(s[c])) {
                int const y = scaled(s[c]);
                ranges[c * series.size() + si] = {std::min(y, baseline_y), std::max(y, baseline_y)};
            }
        }
    }
    std::vector<std::string> bar_cells(series.size());
    for (std::size_t si = 0; si < series.size(); ++si) {
        std::string_view const color = cfg.colors.empty() ? std::string_view{}
                                                          : cfg.colors[si % cfg.colors.size()];
        bar_cells[si] = detail::colorize(cfg.bar_symbol, color);
    }
    int const offset = detail::effective_offset(cfg.offset);

    for (int r = 0; r < rows; ++r) {
        if (r != 0) {
            out += '\n';
        }
        // Y 軸ラベルと軸シンボル
        double const label_value = maximum - (r * interval / (rows > 1 ? rows - 1 : 1));
        std::string const label = detail::format_label(cfg.format, label_value);
        int const label_len = static_cast<int>(label.size());
        int const margin = std::max(offset - label_len, 0);
        out.append(static_cast<std::size_t>(margin), ' ');
        out.append(label);
        out.append((r == zero_y) ? cfg.symbols[0] : cfg.symbols[1]);

        // カテゴリごとの棒
        for (std::size_t c = 0; c < categories; ++c) {
            for (std::size_t si = 0; si < series.size(); ++si) {
                BarRange const range = ranges[c * series.size() + si];
                if (r >= range.lo && r <= range.hi) {
                    out.append(bar_cells[si]);
                } else {
                    out += ' ';
                }
            }
            if (c + 1 < categories) {
                out += ' ';
            }
        }
    }
    return out;
}

/** @brief 複数系列 (vector) を vbar に描画する */
[[nodiscard]] inline auto vbar(std::vector<std::vector<double>> const& series, Config const& cfg = {})
    -> std::string {
    auto const views = detail::make_series_view(series);
    return vbar(std::span<std::span<double const> const>{views}, cfg);
}

/**
 * @brief 単一系列を垂直棒グラフに描画する (ASCII)
 * @param series 値の列 (NaN で欠損を表せる)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
/** @brief 単一系列 (span) を vbar に描画する */
[[nodiscard]] inline auto vbar(std::span<double const> series, Config const& cfg = {})
    -> std::string {
    std::array<std::span<double const>, 1> views{series};
    return vbar(std::span<std::span<double const> const>{views}, cfg);
}

/** @brief 単一系列 (初期化子リスト) を vbar に描画する */
[[nodiscard]] inline auto vbar(std::initializer_list<double> series, Config const& cfg = {})
    -> std::string {
    return vbar(std::span<double const>{series.begin(), series.size()}, cfg);
}

/**
 * @brief 複数系列を垂直棒グラフに描画する (Braille)
 * @details
 * 各値を Braille 文字でゼロラインから上方向に延ばした棒で表現する。
 * Braille 文字は 1 文字あたり 4行のドットを持ち、細かい高さ表現が可能。
 * 系列が複数の場合、カテゴリごとに系列分の棒を横に並べる。
 * @param series 系列のリスト (NaN はスキップされる)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
[[nodiscard]] inline auto vbar_braille(std::span<std::span<double const> const> const series, Config const& cfg = {})
    -> std::string {
    if (series.empty()) {
        return {};
    }

    // NaN を無視した全体の最小/最大
    auto const [data_min, data_max] = detail::min_max(series);
    if (data_min > data_max) {
        return {};
    }

    auto const [minimum, maximum, interval] = detail::resolve_min_max(data_min, data_max, cfg);

    // セル行数 (各セルが 4 ピクセル行)
    double const cell_height = cfg.height.value_or(10.0);
    detail::validate_dimension(cell_height, "The effective height must be finite and within range.");
    int const cell_rows = std::max(static_cast<int>(std::lround(cell_height)), 1);
    int const px_rows = cell_rows * 4;

    // 値 → ピクセル行 (0 = 最小値(画面最下部), px_rows-1 = 最大値(画面最上部))。
    // 範囲外はクランプする (plot() と同様)
    auto const scaled = [&](double const v) -> int {
        if (interval <= 0.0) {
            return (px_rows - 1) / 2;
        }
        auto const cv = std::min(std::max(v, minimum), maximum);
        return static_cast<int>(detail::py_round((cv - minimum) / interval * (px_rows - 1)));
    };
    bool const has_zero = minimum <= 0.0 && maximum >= 0.0;
    int const zero_py = has_zero ? scaled(0.0) : -1;
    int const baseline_py = has_zero ? zero_py : (minimum > 0.0 ? 0 : px_rows - 1);

    // カテゴリ数 (全系列の最大長)
    std::size_t const categories = detail::max_categories(series);
    // グリッドのピクセル列数 = 各カテゴリ (系列数×2) + カテゴリ間間隔 (categories - 1)
    std::size_t const px_cols = categories > 0 ? categories * (series.size() * 2 + 1) - 1 : 0;
    int const cell_cols = static_cast<int>((px_cols + 1) / 2);

    detail::BrailleGrid grid{cell_rows, cell_cols};

    // 各カテゴリの各系列の棒を描画 (系列 s はカテゴリ c 内のピクセル列
    // c*(2*series.size()+1) + 2*s から 2 ピクセル幅)
    for (std::size_t c = 0; c < categories; ++c) {
        for (std::size_t si = 0; si < series.size(); ++si) {
            auto const& s = series[si];
            if (c >= s.size() || !detail::is_number(s[c])) {
                continue;
            }
            int const py = scaled(s[c]);
            int const lo = std::min(py, baseline_py);
            int const hi = std::max(py, baseline_py);
            int const x0 = static_cast<int>(c * (series.size() * 2 + 1) + si * 2);
            std::string_view const color = cfg.colors.empty() ? std::string_view{}
                                                             : cfg.colors[si % cfg.colors.size()];
            grid.fill_vline(x0, lo, hi, color);
            grid.fill_vline(x0 + 1, lo, hi, color);
        }
    }

    // Y 軸ラベルと軸シンボル
    int const offset = detail::effective_offset(cfg.offset);
    auto const& symbols = cfg.symbols;
    int const zero_line = has_zero ? (cell_rows - 1 - zero_py / 4) : -1;

    std::string out;
    std::size_t const cell_bytes = 3 + (cfg.colors.empty() ? 0 : 16);
    out.reserve(static_cast<std::size_t>(cell_rows) *
        (static_cast<std::size_t>(offset) + 16 + static_cast<std::size_t>(cell_cols) * cell_bytes));
    for (int i = 0; i < cell_rows; ++i) {
        double const label_value = (cell_rows > 1)
            ? maximum - (i * interval / (cell_rows - 1))
            : maximum;
        std::string const label = detail::format_label(cfg.format, label_value);

        if (i != 0) {
            out += '\n';
        }
        int const col = std::max(offset - static_cast<int>(label.size()), 0);
        out.append(static_cast<std::size_t>(col), ' ');
        out.append(label);
        out.append((i == zero_line) ? symbols[0] : symbols[1]);
        grid.append_line_to(out, cell_rows - 1 - i);
    }
    return out;
}

/** @brief 複数系列 (vector) を vbar_braille に描画する */
[[nodiscard]] inline auto vbar_braille(std::vector<std::vector<double>> const& series, Config const& cfg = {})
    -> std::string {
    auto const views = detail::make_series_view(series);
    return vbar_braille(std::span<std::span<double const> const>{views}, cfg);
}

/**
 * @brief 単一系列を垂直棒グラフに描画する (Braille)
 * @param series 値の列 (NaN で欠損を表せる)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
/** @brief 単一系列 (span) を vbar_braille に描画する */
[[nodiscard]] inline auto vbar_braille(std::span<double const> series, Config const& cfg = {})
    -> std::string {
    std::array<std::span<double const>, 1> views{series};
    return vbar_braille(std::span<std::span<double const> const>{views}, cfg);
}

/** @brief 単一系列 (初期化子リスト) を vbar_braille に描画する */
[[nodiscard]] inline auto vbar_braille(std::initializer_list<double> series, Config const& cfg = {})
    -> std::string {
    return vbar_braille(std::span<double const>{series.begin(), series.size()}, cfg);
}

/**
 * @brief 単一系列を Braille 文字で描画する
 * @param series 値の列 (NaN で欠損を表せる)
 * @param cfg    描画設定
 * @return グラフ文字列。空系列や全 NaN なら空文字列
 * @throws std::invalid_argument min が max より大きい場合
 */
/** @brief 単一系列 (span) を plot_braille に描画する */
[[nodiscard]] inline auto plot_braille(std::span<double const> series, Config const& cfg = {})
    -> std::string {
    std::array<std::span<double const>, 1> views{series};
    return plot_braille(std::span<std::span<double const> const>{views}, cfg);
}

/** @brief 単一系列 (初期化子リスト) を plot_braille に描画する */
[[nodiscard]] inline auto plot_braille(std::initializer_list<double> series, Config const& cfg = {})
    -> std::string {
    return plot_braille(std::span<double const>{series.begin(), series.size()}, cfg);
}

} // namespace txtchart

#undef TXTCHARTPP_THROW

#endif // TXTCHARTPP_TXT_CHART_HPP
