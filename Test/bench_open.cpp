import std;
import cppxls.core;
import cppxls.xls;

#include "args.hpp"

namespace {

auto now_ms() -> double {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

auto bench_mode(const std::filesystem::path& pth_file,
                cppxls::core::OpenMode e_mode, std::size_t st_rounds)
    -> double {
  const auto fn_tick = [&] {
    std::uint64_t u8_cells{0};
    const auto res_wb{cppxls::xls::open_workbook_file(pth_file, e_mode)};
    if (!res_wb) {
      std::println("error: {} ({})", res_wb.error().str_message,
                   cppxls::core::error_text(res_wb.error().u1_code));
      std::exit(1);
    }
    const cppxls::core::Workbook& wb{*res_wb};
    for (std::size_t st_i{0}; st_i < wb.vec_sheets.size(); ++st_i) {
      if (wb.vec_sheets[st_i].e_type != cppxls::core::SheetKind::kWorksheet) {
        continue;
      }
      const auto res_ws{cppxls::xls::parse_worksheet(wb, st_i)};
      if (!res_ws) {
        std::println("error: {}", res_ws.error().str_message);
        std::exit(1);
      }
      for (const cppxls::core::RowData& row : res_ws->vec_rows) {
        for (const cppxls::core::Cell& cell : row.vec_cells) {
          const cppxls::core::CellText text{cppxls::core::cell_text(wb, cell)};
          u8_cells += text.str_value.size();
        }
      }
    }
    return u8_cells;
  };
  const std::uint64_t ku8_cells{fn_tick()};
  double fp8_best{std::numeric_limits<double>::max()};
  for (std::size_t st_r{0}; st_r < st_rounds; ++st_r) {
    const double fp8_t0{now_ms()};
    const std::uint64_t ku8_round{fn_tick()};
    const double fp8_t1{now_ms()};
    if (ku8_round != ku8_cells) {
      std::println("error: cells-chars {} != {}", ku8_round, ku8_cells);
      std::exit(1);
    }
    fp8_best = std::min(fp8_best, fp8_t1 - fp8_t0);
  }
  std::println("  cells-chars {}", ku8_cells);
  return fp8_best;
}

}

auto main(int argc, char** argv) -> int {
  if (argc < 2) {
    std::println("usage: xls_bench <file.xls> [rounds=20]");
    return 1;
  }
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(argc, argv)};
  const std::filesystem::path pth_file{vec_args[1]};
  const std::size_t kst_rounds{
      argc > 2
          ? static_cast<std::size_t>(
                std::max(1, cppxls::test::fn_arg_int(vec_args[2])))
          : std::size_t{20}};
  std::println("file {} rounds {} (min of N after 1 warmup)",
               pth_file.string(), kst_rounds);
  const double fp8_full{bench_mode(pth_file, cppxls::core::OpenMode::eFull,
                                   kst_rounds)};
  const double fp8_fast{bench_mode(pth_file, cppxls::core::OpenMode::eFastRead,
                                   kst_rounds)};
  std::println("full {:.3f} ms", fp8_full);
  std::println("fast {:.3f} ms", fp8_fast);
  if (fp8_fast > 0.0) {
    std::println("speedup {:.2f}x", fp8_full / fp8_fast);
  }
  return 0;
}
