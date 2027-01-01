/**
 * @file test/test_wasi_minimal_zero.cpp
 * @brief TXTCHARTPP_WASI_MINIMAL=0 で hosted モードが有効になることの検証。
 */
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "txtchartpp/txtchart.hpp"

#ifdef TXTCHARTPP_THROW
#  error "TXTCHARTPP_THROW must not leak into the global macro namespace"
#endif

#if TXTCHARTPP_WASI_MINIMAL != 0
#  error "TXTCHARTPP_WASI_MINIMAL=0 must disable WASI minimal mode"
#endif

int main() {
    int failed = 0;
    try {
        txtchart::Config cfg;
        cfg.min = 10.0;
        cfg.max = 1.0;
        (void)txtchart::plot(std::vector<double>{1, 2, 3}, cfg);
        std::printf("FAIL: expected std::invalid_argument\n");
        ++failed;
    } catch (std::invalid_argument const&) {
    }

    txtchart::Config fmt_cfg;
    fmt_cfg.height = 2.0;
    fmt_cfg.format = "{:.0f}";
    auto const chart = txtchart::plot(std::vector<double>{10, 20, 30}, fmt_cfg);
    if (chart.find("30") == std::string::npos || chart.find("30.00") != std::string::npos) {
        std::printf("FAIL: hosted format was not applied\n");
        ++failed;
    }

    if (failed == 0) std::printf("test_wasi_minimal_zero: all ok\n");
    return failed == 0 ? 0 : 1;
}
