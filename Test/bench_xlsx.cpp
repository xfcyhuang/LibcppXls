import std;

#include "synth.hpp"
#include "xls/reader.hpp"
#include "xlsx/reader.hpp"
#include "core/ooxml_crypt.hpp"
#include "xlsx/seq.hpp"

namespace {

using cppxls::test::make_xlsx;
using cppxls::test::XlsxSpec;

constexpr std::array<std::string_view, 8> karr_cols{
    "A", "B", "C", "D", "E", "F", "G", "H"};

auto big_xlsx(std::size_t kst_rows, std::size_t kst_cols) {
  std::string str_data{"<sheetData>"};
  for (std::size_t st_r{1}; st_r <= kst_rows; ++st_r) {
    str_data += "<row r=\"" + std::to_string(st_r) + "\">";
    for (std::size_t st_c{0}; st_c < kst_cols; ++st_c) {
      str_data += "<c r=\"" + std::string{karr_cols[st_c]} +
                  std::to_string(st_r) + "\"><v>" +
                  std::to_string(st_r * 10 + st_c) + "</v></c>";
    }
    str_data += "</row>";
  }
  str_data += "</sheetData>";
  XlsxSpec spec;
  spec.str_sheet1 = std::move(str_data);
  return make_xlsx(spec);
}

auto now_ms() -> std::chrono::milliseconds {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now().time_since_epoch());
}

auto drain_seq(const std::vector<std::byte>& vec_file) -> std::size_t {
  auto res{cppxls::xlsx::seq_open_buffer(vec_file, {})};
  if (!res) {
    std::println("seq open failed: {}", res.error().str_message);
    return 0;
  }
  std::size_t st_cells{0};
  while (true) {
    const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res)};
    if (!res_sheet || !res_sheet->has_value()) {
      break;
    }
    while (true) {
      const auto res_cell{cppxls::xlsx::seq_cell_next(*res)};
      if (!res_cell || !res_cell->has_value()) {
        break;
      }
      ++st_cells;
    }
  }
  return st_cells;
}

}

auto main() -> int {
  constexpr std::size_t kst_rows{20000};
  constexpr std::size_t kst_cols{8};
  const std::vector<std::byte> vec_file{big_xlsx(kst_rows, kst_cols)};
  std::println("sheet: {}x{} cells ({} KB stored zip)", kst_rows, kst_cols,
               vec_file.size() / 1024);

  std::size_t st_full_cells{0};
  const auto t0{now_ms()};
  for (int i{0}; i < 5; ++i) {
    auto res{cppxls::xlsx::open_xlsx_owned(
        std::vector<std::byte>{vec_file}, cppxls::xls::OpenMode::eFull, {})};
    if (!res) {
      std::println("open failed: {}", res.error().str_message);
      return 1;
    }
    const auto res_ws{cppxls::xls::parse_worksheet(*res, 0)};
    st_full_cells = cppxls::xls::worksheet_row_count(*res_ws);
  }
  const auto t1{now_ms()};
  std::size_t st_seq_cells{0};
  for (int i{0}; i < 5; ++i) {
    st_seq_cells = drain_seq(vec_file);
  }
  const auto t2{now_ms()};

  const auto ms_full{(t1 - t0).count() / 5};
  const auto ms_seq{(t2 - t1).count() / 5};
  std::println("full:  {} ms/pass ({} rows)", ms_full, st_full_cells);
  std::println("seq:   {} ms/pass ({} cells)", ms_seq, st_seq_cells);
  if (ms_seq > 0) {
    std::println("speedup: {:.2f}x",
                 static_cast<double>(ms_full) / static_cast<double>(ms_seq));
  }

  const std::vector<std::byte> vec_salt(16, std::byte{0x41});
  const auto tk0{now_ms()};
  for (int i{0}; i < 3; ++i) {
    (void)cppxls::core::ooxml_agile_key(vec_salt, "SHA512", 100000, 256,
                                        vec_salt, "bench-pw");
  }
  const auto tk1{now_ms()};
  std::println("agile kdf spin=100000: {} ms/run",
               (tk1 - tk0).count() / 3);
  return 0;
}
