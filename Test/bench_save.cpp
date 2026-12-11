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

auto fixture(std::size_t st_rows) -> cppxls::xls::WriteWorkbook {
  cppxls::xls::WriteWorkbook wwb_out{};
  cppxls::xls::WriteSheet sheet_out{};
  sheet_out.str_name = "\xE6\x95\xB0\xE6\x8D\xAE";
  sheet_out.vec_cells.reserve(st_rows * 3);
  for (std::size_t st_r{0}; st_r < st_rows; ++st_r) {
    const auto u4_row{static_cast<std::uint32_t>(st_r)};
    std::array<char, 24> arr_buf{};
    const auto res_fmt{std::to_chars(arr_buf.data(),
                                     std::to_address(arr_buf.end()), st_r)};
    const std::string str_r{arr_buf.data(), res_fmt.ptr};
    sheet_out.vec_cells.push_back(cppxls::xls::WriteCell{
        .u4_row = u4_row,
        .u4_col = 0,
        .opt_str = std::string{"\xE9\xA1\xB9\xE7\x9B\xAE-" + str_r}});
    sheet_out.vec_cells.push_back(cppxls::xls::WriteCell{
        .u4_row = u4_row, .u4_col = 1,
        .fp8_value = static_cast<double>(st_r) * 1.5});
    sheet_out.vec_cells.push_back(cppxls::xls::WriteCell{
        .u4_row = u4_row, .u4_col = 2,
        .opt_str = std::string{"\xE5\xA4\x87\xE6\xB3\xA8\xE6\x96\x87\xE6\x9C\xAC"
                               "\xF0\x9F\x98\x80-"} + str_r});
  }
  for (std::uint16_t u2_r{0}; u2_r < 2000 && u2_r < st_rows; ++u2_r) {
    sheet_out.vec_merges.push_back(cppxls::core::MergeRange{u2_r, u2_r, 0, 2});
  }
  wwb_out.vec_sheets = {std::move(sheet_out)};
  return wwb_out;
}

auto bench_mode(const cppxls::xls::WriteWorkbook& wwb_source,
                cppxls::xls::SaveMode e_mode, std::size_t st_rounds)
    -> double {
  const auto fn_tick = [&] {
    const auto res_write{cppxls::xls::write_workbook_bytes(wwb_source, e_mode)};
    if (!res_write) {
      std::println("error: {}", res_write.error().str_message);
      std::exit(1);
    }
    return res_write->size();
  };
  const std::size_t st_bytes{fn_tick()};
  double fp8_best{std::numeric_limits<double>::max()};
  for (std::size_t st_r{0}; st_r < st_rounds; ++st_r) {
    const double fp8_t0{now_ms()};
    const std::size_t st_round{fn_tick()};
    const double fp8_t1{now_ms()};
    if (st_round != st_bytes) {
      std::println("error: bytes {} != {}", st_round, st_bytes);
      std::exit(1);
    }
    fp8_best = std::min(fp8_best, fp8_t1 - fp8_t0);
  }
  std::println("  bytes {}", st_bytes);
  return fp8_best;
}

}

auto main(int i4_argc, char** p_argv) -> int {
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(i4_argc, p_argv)};
  const std::size_t st_rows{
      i4_argc > 1
          ? static_cast<std::size_t>(cppxls::test::fn_arg_int(vec_args[1]))
          : std::size_t{20000}};
  const std::size_t st_rounds{
      i4_argc > 2
          ? static_cast<std::size_t>(
                std::max(1, cppxls::test::fn_arg_int(vec_args[2])))
          : std::size_t{20}};
  const cppxls::xls::WriteWorkbook wwb_source{fixture(st_rows)};
  std::println("rows {} cells {} rounds {} (min of N after 1 warmup)", st_rows,
               wwb_source.vec_sheets[0].vec_cells.size(), st_rounds);
  const auto res_full{cppxls::xls::write_workbook_bytes(wwb_source)};
  const auto res_fast{cppxls::xls::write_workbook_bytes(
      wwb_source, cppxls::xls::SaveMode::eFastWrite)};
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
  const double fp8_full{
      bench_mode(wwb_source, cppxls::xls::SaveMode::eFull, st_rounds)};
  const double fp8_fast{
      bench_mode(wwb_source, cppxls::xls::SaveMode::eFastWrite, st_rounds)};
  std::println("full {:.3f} ms", fp8_full);
  std::println("fast {:.3f} ms", fp8_fast);
  if (fp8_fast > 0.0) {
    std::println("speedup {:.2f}x", fp8_full / fp8_fast);
  }
  return 0;
}
