import std;

#include "core/cell.hpp"
#include "writer/biff.hpp"

namespace {

auto fixture(std::size_t kst_rows) -> cppxls::writer::WriteWorkbook {
  cppxls::writer::WriteWorkbook wb;
  cppxls::writer::WriteSheet sheet;
  sheet.str_name = "\xE6\x95\xB0\xE6\x8D\xAE";
  sheet.vec_cells.reserve(kst_rows * 3);
  for (std::size_t st_r{0}; st_r < kst_rows; ++st_r) {
    const auto ku2_row{static_cast<std::uint16_t>(st_r)};
    sheet.vec_cells.push_back(cppxls::writer::WriteCell{
        .u2_row = ku2_row, .u2_col = 0,
        .opt_str = std::string{"\xE9\xA1\xB9\xE7\x9B\xAE-" +
                               std::to_string(st_r)}});
    sheet.vec_cells.push_back(cppxls::writer::WriteCell{
        .u2_row = ku2_row, .u2_col = 1,
        .fp8_value = static_cast<double>(st_r) * 1.5});
    sheet.vec_cells.push_back(cppxls::writer::WriteCell{
        .u2_row = ku2_row, .u2_col = 2,
        .opt_str = std::string{"\xE5\xA4\x87\xE6\xB3\xA8\xE6\x96\x87\xE6\x9C\xAC"
                               "\xF0\x9F\x98\x80-"} +
                               std::to_string(st_r)});
  }
  for (std::uint16_t u2_r{0}; u2_r < 2000 && u2_r < kst_rows; ++u2_r) {
    sheet.vec_merges.push_back(
        cppxls::core::MergeRange{u2_r, u2_r, 0, 2});
  }
  wb.vec_sheets = {std::move(sheet)};
  return wb;
}

auto bench_mode(const cppxls::writer::WriteWorkbook& wb,
                cppxls::writer::SaveMode e_mode, std::size_t st_rounds)
    -> double {
  const auto tp_start{std::chrono::steady_clock::now()};
  std::size_t st_bytes{0};
  for (std::size_t st_r{0}; st_r < st_rounds; ++st_r) {
    const auto res{cppxls::writer::write_workbook_bytes(wb, e_mode)};
    if (!res) {
      std::println("error: {}", res.error().str_message);
      std::exit(1);
    }
    st_bytes = res->size();
  }
  const auto tp_end{std::chrono::steady_clock::now()};
  const std::chrono::duration<double> dur{tp_end - tp_start};
  std::println("  bytes {}", st_bytes);
  return dur.count() * 1000.0 / static_cast<double>(st_rounds);
}

}

auto main(int argc, char** argv) -> int {
  const std::size_t kst_rows{argc > 1
                                 ? static_cast<std::size_t>(std::atoi(argv[1]))
                                 : std::size_t{20000}};
  const std::size_t kst_rounds{argc > 2
                                   ? static_cast<std::size_t>(
                                         std::max(1, std::atoi(argv[2])))
                                   : std::size_t{20}};
  const cppxls::writer::WriteWorkbook wb{fixture(kst_rows)};
  std::println("rows {} cells {} rounds {}", kst_rows, wb.vec_sheets[0].vec_cells.size(),
               kst_rounds);
  const auto res_full{cppxls::writer::write_workbook_bytes(wb)};
  const auto res_fast{cppxls::writer::write_workbook_bytes(
      wb, cppxls::writer::SaveMode::eFastWrite)};
  if (!res_full || !res_fast) {
    std::println("error: {} / {}",
                 res_full ? std::string{"ok"} : res_full.error().str_message,
                 res_fast ? std::string{"ok"} : res_fast.error().str_message);
    return 1;
  }
  if (*res_full != *res_fast) {
    std::println("error: fast bytes differ from full");
    return 1;
  }
  const double fp8_full{bench_mode(wb, cppxls::writer::SaveMode::eFull,
                                   kst_rounds)};
  const double fp8_fast{bench_mode(wb, cppxls::writer::SaveMode::eFastWrite,
                                   kst_rounds)};
  std::println("full {:.3f} ms/round", fp8_full);
  std::println("fast {:.3f} ms/round", fp8_fast);
  if (fp8_fast > 0.0) {
    std::println("speedup {:.2f}x", fp8_full / fp8_fast);
  }
  return 0;
}
