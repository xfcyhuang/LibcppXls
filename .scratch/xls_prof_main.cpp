import std;

#include "synth.hpp"
#include "xls/reader.hpp"

namespace xlsprof {
struct Buckets {
  unsigned long long u8_freq_mhz{0};
  unsigned long long u8_step{0};
  unsigned long long u8_sst_decode{0};
  unsigned long long u8_pend{0};
  unsigned long long u8_grid{0};
  unsigned long long u8_globals{0};
};
extern Buckets g_prof;
}  // namespace xlsprof

namespace {

using cppxls::test::CorpusParams;
using cppxls::test::CorpusScale;
using cppxls::test::CorpusShape;
using cppxls::test::corpus_params;
using cppxls::test::make_corpus_xls;

auto ms(unsigned long long u8_ticks) -> double {
  return static_cast<double>(u8_ticks) /
         static_cast<double>(xlsprof::g_prof.u8_freq_mhz) / 1000.0;
}

}  // namespace

auto main() -> int {
  {
    const auto tp0{std::chrono::steady_clock::now()};
    const unsigned long long ku8_t0{__rdtsc()};
    for (;;) {
      const auto tp1{std::chrono::steady_clock::now()};
      if (std::chrono::duration<double>(tp1 - tp0).count() > 0.2) {
        xlsprof::g_prof.u8_freq_mhz =
            static_cast<unsigned long long>(
                (__rdtsc() - ku8_t0) /
                (std::chrono::duration<double, std::micro>(tp1 - tp0).count())) +
            1;
        break;
      }
    }
  }
  std::println("tsc {} MHz", xlsprof::g_prof.u8_freq_mhz);
  for (const auto [kchr_label, e_shape] :
       std::array<std::pair<const char*, CorpusShape>, 2>{
           std::pair{"dense L", CorpusShape::eDense},
           std::pair{"sst L", CorpusShape::eSst}}) {
    const CorpusParams params{corpus_params(e_shape, CorpusScale::eL, false)};
    const auto res_file{make_corpus_xls(e_shape, params)};
    if (!res_file) {
      std::println("corpus make failed");
      return 1;
    }
    auto& prof{xlsprof::g_prof};
    prof.u8_step = prof.u8_sst_decode = prof.u8_pend = prof.u8_grid = 0;
    const unsigned long long ku8_t0{__rdtsc()};
    const auto res_wb{
        cppxls::xls::open_workbook_buffer(*res_file, cppxls::xls::OpenMode::eFull)};
    const unsigned long long ku8_open{__rdtsc()};
    const auto res_ws{cppxls::xls::parse_worksheet(*res_wb, 0)};
    const unsigned long long ku8_done{__rdtsc()};
    if (!res_wb || !res_ws) {
      std::println("pipeline failed");
      return 1;
    }
    std::size_t st_cells{0};
    for (const auto& row : res_ws->vec_rows) {
      st_cells += row.vec_cells.size();
    }
    std::println("== {} ({} cells) ==", kchr_label, st_cells);
    std::println("  open  wall {:8.1f} ms", ms(ku8_open - ku8_t0));
    std::println("  sheet wall {:8.1f} ms", ms(ku8_done - ku8_open));
    std::println("  total wall {:8.1f} ms", ms(ku8_done - ku8_t0));
    std::println("  step (rec hdr)   {:8.1f} ms", ms(prof.u8_step));
    std::println("  sst decode       {:8.1f} ms", ms(prof.u8_sst_decode));
    std::println("  pend add         {:8.1f} ms", ms(prof.u8_pend));
    std::println("  pend flush+merge {:8.1f} ms", ms(prof.u8_grid));
  }
  return 0;
}
