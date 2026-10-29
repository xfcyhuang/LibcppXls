import std;

#include "ro/reader.hpp"
#include "synth.hpp"
#include "xls/reader.hpp"
#include "xlsx/reader.hpp"

namespace {

using cppxls::test::ByteBuilder;
using cppxls::test::XlsxSpec;
using cppxls::test::join;
using cppxls::test::make_xlsx;
using cppxls::test::make_ole;
using cppxls::test::rec;

constexpr std::size_t kStRows{20000};
constexpr std::size_t kStRowsXls{400};
constexpr std::size_t kStCols{8};
constexpr std::array<std::string_view, 8> karr_cols{
    "A", "B", "C", "D", "E", "F", "G", "H"};

auto big_xlsx() -> std::vector<std::byte> {
  std::string str_data{"<sheetData>"};
  for (std::size_t st_r{1}; st_r <= kStRows; ++st_r) {
    str_data += "<row r=\"" + std::to_string(st_r) + "\">";
    for (std::size_t st_c{0}; st_c < kStCols; ++st_c) {
      str_data += "<c r=\"" + std::string{karr_cols[st_c]} +
                  std::to_string(st_r);
      if (st_c == kStCols - 1) {
        str_data += "\" s=\"1\"";
      } else {
        str_data += "\"";
      }
      str_data += "><v>" + std::to_string(40000 + st_r) + "</v></c>";
    }
    str_data += "</row>";
  }
  str_data += "</sheetData>";
  XlsxSpec spec;
  spec.str_styles =
      "<cellXfs count=\"2\"><xf numFmtId=\"0\"/><xf numFmtId=\"14\"/></cellXfs>";
  spec.str_sheet1 = std::move(str_data);
  return make_xlsx(spec);
}

auto big_xls() -> std::vector<std::byte> {
  ByteBuilder sst;
  sst.u4(1).u4(1).u2(3).u1(0).raw("AAA");
  const std::vector<std::byte> vec_sst{rec(0x00FC, sst.take())};
  std::vector<std::byte> vec_cells;
  for (std::uint32_t u4_row{0}; u4_row < kStRowsXls; ++u4_row) {
    for (std::uint16_t u2_col{0}; u2_col < kStCols; ++u2_col) {
      ByteBuilder number;
      number.u2(static_cast<std::uint16_t>(u4_row))
          .u2(u2_col)
          .u2(0)
          .f8(static_cast<double>(u4_row) * 10.0 + u2_col);
      const std::vector<std::byte> vec_rec{rec(0x0203, number.take())};
      vec_cells.insert(vec_cells.end(), vec_rec.begin(), vec_rec.end());
    }
  }
  const std::uint32_t ku4_pos{
      static_cast<std::uint32_t>(cppxls::test::bof_globals().size() + 13 +
                                 vec_sst.size() + 4)};
  return make_ole(
      join({cppxls::test::bof_globals(),
            cppxls::test::boundsheet(ku4_pos), vec_sst,
            cppxls::test::eof_rec(), cppxls::test::bof_sheet(),
            std::move(vec_cells), cppxls::test::eof_rec()}),
      cppxls::test::default_spec());
}

auto now_ms() -> std::chrono::milliseconds {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now().time_since_epoch());
}

auto ro_read_checksum(const std::vector<std::byte>& vec_file)
    -> std::uint64_t {
  auto res{cppxls::ro::Reader::open_buffer(vec_file)};
  if (!res) {
    std::println("ro open failed: {}", res.error().str_message);
    return 0;
  }
  auto res_grid{(*res).read(0, cppxls::ro::ReadOpts{})};
  if (!res_grid) {
    std::println("ro read failed: {}", res_grid.error().str_message);
    return 0;
  }
  std::uint64_t u8_sum{0};
  for (const std::vector<cppxls::ro::CellValue>& vec_row :
       res_grid->vec_rows) {
    for (const cppxls::ro::CellValue& val : vec_row) {
      if (const auto* p_i{std::get_if<std::int64_t>(&val)}) {
        u8_sum += static_cast<std::uint64_t>(*p_i);
      }
    }
  }
  return u8_sum;
}

auto raw_checksum(const std::vector<std::byte>& vec_file, bool b_xlsx)
    -> std::uint64_t {
  std::uint64_t u8_sum{0};
  if (b_xlsx) {
    auto res{cppxls::xlsx::open_xlsx_buffer(
        vec_file, cppxls::xls::OpenMode::eFastRead, "")};
    if (!res) {
      std::println("raw open failed: {}", res.error().str_message);
      return 0;
    }
    auto res_ws{cppxls::xls::parse_worksheet(*res, 0)};
    if (!res_ws) {
      return 0;
    }
    for (const cppxls::xls::RowData& row : res_ws->vec_rows) {
      for (const cppxls::xls::Cell& cell : row.vec_cells) {
        u8_sum += static_cast<std::uint64_t>(cell.fp8_value);
      }
    }
    return u8_sum;
  }
  auto res{cppxls::xls::open_workbook_buffer(vec_file,
                                             cppxls::xls::OpenMode::eFastRead)};
  if (!res) {
    std::println("raw open failed: {}", res.error().str_message);
    return 0;
  }
  auto res_ws{cppxls::xls::parse_worksheet(*res, 0)};
  if (!res_ws) {
    return 0;
  }
  for (const cppxls::xls::RowData& row : res_ws->vec_rows) {
    for (const cppxls::xls::Cell& cell : row.vec_cells) {
      u8_sum += static_cast<std::uint64_t>(cell.fp8_value);
    }
  }
  return u8_sum;
}

auto iter_checksum(const std::vector<std::byte>& vec_file) -> std::uint64_t {
  auto res{cppxls::ro::Reader::open_buffer(vec_file)};
  if (!res) {
    std::println("ro open failed: {}", res.error().str_message);
    return 0;
  }
  auto res_it{(*res).iter_rows(0)};
  if (!res_it) {
    std::println("iter_rows failed: {}", res_it.error().str_message);
    return 0;
  }
  std::uint64_t u8_sum{0};
  while (true) {
    const auto res_row{(*res_it).next()};
    if (!res_row || !*res_row) {
      break;
    }
    for (const cppxls::ro::CellValue& val : **res_row) {
      if (const auto* p_i{std::get_if<std::int64_t>(&val)}) {
        u8_sum += static_cast<std::uint64_t>(*p_i);
      }
    }
  }
  return u8_sum;
}

template <typename Fn>
auto run_rounds(std::string_view str_name, Fn fn, std::uint64_t ku8_expect)
    -> void {
  std::chrono::milliseconds ms_total{0};
  for (int i_round{0}; i_round < 3; ++i_round) {
    const auto ms_start{now_ms()};
    const std::uint64_t ku8_sum{fn()};
    const auto ms_end{now_ms()};
    ms_total += ms_end - ms_start;
    if (ku8_sum != ku8_expect) {
      std::println("{} checksum mismatch {} != {}", str_name, ku8_sum,
                   ku8_expect);
    }
  }
  std::println("{}: {} ms (3 rounds)", str_name, ms_total.count());
}

}

auto main() -> int {
  const std::vector<std::byte> vec_xlsx{big_xlsx()};
  const std::vector<std::byte> vec_xls{big_xls()};
  std::uint64_t ku8_expect_raw{0};
  std::uint64_t ku8_expect_typed{0};
  for (std::size_t st_r{1}; st_r <= kStRows; ++st_r) {
    for (std::size_t st_c{0}; st_c < kStCols; ++st_c) {
      ku8_expect_raw += 40000 + st_r;
      if (st_c < kStCols - 1) {
        ku8_expect_typed += 40000 + st_r;
      }
    }
  }
  std::uint64_t ku8_expect_xls{0};
  for (std::size_t st_r{0}; st_r < kStRowsXls; ++st_r) {
    for (std::size_t st_c{0}; st_c < kStCols; ++st_c) {
      ku8_expect_xls += static_cast<std::uint64_t>(st_r * 10 + st_c);
    }
  }
  run_rounds("xlsx ro::read", [&vec_xlsx] { return ro_read_checksum(vec_xlsx); },
             ku8_expect_typed);
  run_rounds("xlsx raw engine",
             [&vec_xlsx] { return raw_checksum(vec_xlsx, true); },
             ku8_expect_raw);
  run_rounds("xlsx ro::iter_rows", [&vec_xlsx] { return iter_checksum(vec_xlsx); },
             ku8_expect_typed);
  run_rounds("xls ro::read", [&vec_xls] { return ro_read_checksum(vec_xls); },
             ku8_expect_xls);
  run_rounds("xls raw engine",
             [&vec_xls] { return raw_checksum(vec_xls, false); },
             ku8_expect_xls);
  return 0;
}
