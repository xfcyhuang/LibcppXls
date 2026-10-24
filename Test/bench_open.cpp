import std;

#include "reader/biff.hpp"

namespace {

auto bench_mode(const std::filesystem::path& pth_file,
                cppxls::reader::OpenMode e_mode, std::size_t st_rounds)
    -> double {
  const auto tp_start{std::chrono::steady_clock::now()};
  std::uint64_t u8_cells{0};
  for (std::size_t st_r{0}; st_r < st_rounds; ++st_r) {
    const auto res_wb{cppxls::reader::open_workbook_file(pth_file, e_mode)};
    if (!res_wb) {
      std::println("error: {} ({})", res_wb.error().str_message,
                   cppxls::core::to_string(res_wb.error().u1_code));
      std::exit(1);
    }
    const cppxls::reader::Workbook& wb{*res_wb};
    for (std::size_t st_i{0}; st_i < wb.vec_sheets.size(); ++st_i) {
      if (wb.vec_sheets[st_i].u1_type != 0) {
        continue;
      }
      const auto res_ws{cppxls::reader::parse_worksheet(wb, st_i)};
      if (!res_ws) {
        std::println("error: {}", res_ws.error().str_message);
        std::exit(1);
      }
      for (const cppxls::reader::RowData& row : res_ws->vec_rows) {
        for (const cppxls::reader::Cell& cell : row.vec_cells) {
          const cppxls::reader::CellText text{cppxls::reader::cell_text(wb, cell)};
          u8_cells += text.str_value.size();
        }
      }
    }
  }
  const auto tp_end{std::chrono::steady_clock::now()};
  const std::chrono::duration<double> dur{tp_end - tp_start};
  std::println("  cells-chars {}", u8_cells / (st_rounds > 0 ? st_rounds : 1));
  return dur.count() * 1000.0 / static_cast<double>(st_rounds);
}

}

auto main(int argc, char** argv) -> int {
  if (argc < 2) {
    std::println("usage: xls_bench <file.xls> [rounds=20]");
    return 1;
  }
  const std::filesystem::path pth_file{argv[1]};
  const std::size_t kst_rounds{argc > 2
                                   ? static_cast<std::size_t>(
                                         std::max(1, std::atoi(argv[2])))
                                   : std::size_t{20}};
  std::println("file {} rounds {}", pth_file.string(), kst_rounds);
  const double fp8_full{bench_mode(pth_file, cppxls::reader::OpenMode::eFull,
                                   kst_rounds)};
  const double fp8_fast{bench_mode(pth_file, cppxls::reader::OpenMode::eFastRead,
                                   kst_rounds)};
  std::println("full {:.3f} ms/round", fp8_full);
  std::println("fast {:.3f} ms/round", fp8_fast);
  if (fp8_fast > 0.0) {
    std::println("speedup {:.2f}x", fp8_full / fp8_fast);
  }
  return 0;
}
