import std;
import cppxls.core;
import cppxls.ole;
import cppxls.xls;
import cppxls.xlsx;
import cppxls.test.corpus;

#include "args.hpp"

namespace {

using cppxls::test::CorpusParams;
using cppxls::test::CorpusScale;
using cppxls::test::CorpusShape;
using cppxls::test::corpus_cells;
using cppxls::test::corpus_params;
using cppxls::test::make_corpus_xls;
using cppxls::test::make_corpus_xlsx;

constexpr std::array<CorpusShape, 4> karr_shapes{
    CorpusShape::eDense, CorpusShape::eSst, CorpusShape::eSparse,
    CorpusShape::eRich};
constexpr std::array<CorpusScale, 3> karr_scales{
    CorpusScale::eS, CorpusScale::eM, CorpusScale::eL};
constexpr std::array<std::string_view, 4> karr_shape_names{"dense", "sst",
                                                           "sparse", "rich"};
constexpr std::array<std::string_view, 3> karr_scale_names{"S", "M", "L"};

auto shape_name(CorpusShape e_shape) -> std::string_view {
  return karr_shape_names[static_cast<std::size_t>(e_shape)];
}

auto scale_name(CorpusScale e_scale) -> std::string_view {
  return karr_scale_names[static_cast<std::size_t>(e_scale)];
}

auto now_ms() -> double {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

template <typename Fn>
auto best_of(std::size_t st_rounds, Fn fn_tick) -> double {
  fn_tick(nullptr);
  double fp_best{std::numeric_limits<double>::max()};
  for (std::size_t st_r{0}; st_r < st_rounds; ++st_r) {
    double fp_sink{0};
    const double fp_t0{now_ms()};
    fn_tick(&fp_sink);
    const double fp_t1{now_ms()};
    if (fp_sink >= 0 && fp_t1 - fp_t0 < fp_best) {
      fp_best = fp_t1 - fp_t0;
    }
  }
  return fp_best;
}

struct CopyPool {
  std::vector<std::byte> vec_file;
  std::vector<std::vector<std::byte>> vec_copies;
  std::size_t st_next{0};
};

auto fn_pool_refill(CopyPool& pool, std::size_t st_rounds) -> void {
  pool.vec_copies.assign(st_rounds + 1, pool.vec_file);
  pool.st_next = 0;
}

[[nodiscard]] auto fn_pool_take(CopyPool& pool) -> std::vector<std::byte> {
  if (pool.st_next >= pool.vec_copies.size()) {
    std::println("copy pool exhausted");
    std::exit(1);
  }
  return std::move(pool.vec_copies[pool.st_next++]);
}

struct XlsxTimes {
  double fp_ms_container{0};
  double fp_ms_xml_pass{0};
  double fp_ms_open{0};
  double fp_ms_sheets{0};
  double fp_ms_seq_open{0};
  double fp_ms_seq_pass{0};
  std::size_t st_cells{0};
  std::size_t st_zip_bytes{0};
  std::size_t st_xml_bytes{0};
};

auto zip_entries_bytes(const cppxls::xlsx::ZipFile& zf) -> std::size_t {
  std::size_t st_bytes{0};
  for (const cppxls::xlsx::ZipEntry& entry : zf.vec_entries) {
    const auto res_part{cppxls::xlsx::zip_read(zf, entry)};
    if (!res_part) {
      std::println("zip read failed: {}", res_part.error().str_message);
      std::exit(1);
    }
    st_bytes += res_part->size();
  }
  return st_bytes;
}

auto workbook_cells(const cppxls::core::Workbook& wb) -> std::size_t {
  std::size_t st_cells{0};
  for (std::size_t st_i{0}; st_i < wb.vec_sheets.size(); ++st_i) {
    const auto res_ws{
        wb.b_xlsx ? cppxls::xlsx::parse_xlsx_worksheet(wb, st_i)
                  : cppxls::xls::parse_worksheet(wb, st_i)};
    if (!res_ws) {
      std::println("full pipeline parse failed: {}", res_ws.error().str_message);
      std::exit(1);
    }
    for (const cppxls::core::RowData& row : res_ws->vec_rows) {
      st_cells += row.vec_cells.size();
    }
  }
  return st_cells;
}

auto bench_xlsx_corpus(CorpusShape e_shape, const CorpusParams& params,
                       std::size_t st_rounds) -> XlsxTimes {
  XlsxTimes out;
  out.st_cells = corpus_cells(e_shape, params).size();
  CopyPool pool{};
  pool.vec_file = make_corpus_xlsx(e_shape, params);
  fn_pool_refill(pool, st_rounds);
  out.st_zip_bytes = pool.vec_file.size();

  out.fp_ms_container = best_of(st_rounds, [&](double* fp_sink) {
    auto res_zf{cppxls::xlsx::zip_open_owned(fn_pool_take(pool))};
    if (!res_zf) {
      std::println("zip open failed: {}", res_zf.error().str_message);
      std::exit(1);
    }
    const std::size_t st_bytes{zip_entries_bytes(*res_zf)};
    out.st_xml_bytes = st_bytes;
    if (fp_sink != nullptr && st_bytes == 0) {
      *fp_sink = 1;
    }
  });

  fn_pool_refill(pool, st_rounds);
  out.fp_ms_xml_pass = best_of(st_rounds, [&](double* fp_sink) {
    auto res_zf{cppxls::xlsx::zip_open_owned(fn_pool_take(pool))};
    if (!res_zf) {
      std::exit(1);
    }
    std::size_t st_nodes{0};
    for (const cppxls::xlsx::ZipEntry& entry : res_zf->vec_entries) {
      const auto res_part{cppxls::xlsx::zip_read(*res_zf, entry)};
      if (!res_part) {
        std::exit(1);
      }
      auto res_cur{cppxls::core::xml_open(*res_part)};
      if (!res_cur) {
        std::exit(1);
      }
      while (true) {
        const auto res_kind{cppxls::core::xml_next(*res_cur)};
        if (!res_kind) {
          std::exit(1);
        }
        if (*res_kind == cppxls::core::XmlKind::eEnd) {
          break;
        }
        ++st_nodes;
      }
    }
    if (fp_sink != nullptr && st_nodes == 0) {
      *fp_sink = 1;
    }
  });

  fn_pool_refill(pool, st_rounds);
  out.fp_ms_open = best_of(st_rounds, [&](double* fp_sink) {
    auto res_wb{cppxls::xlsx::open_xlsx_owned(
        fn_pool_take(pool), cppxls::core::OpenMode::eFull, {})};
    if (!res_wb) {
      std::println("open failed: {}", res_wb.error().str_message);
      std::exit(1);
    }
    if (fp_sink != nullptr && res_wb->vec_sheets.empty()) {
      *fp_sink = 1;
    }
  });

  const cppxls::core::Workbook wb{[&] {
    auto res_wb{cppxls::xlsx::open_xlsx_owned(std::vector<std::byte>{pool.vec_file},
                                              cppxls::core::OpenMode::eFull,
                                              {})};
    if (!res_wb) {
      std::exit(1);
    }
    return std::move(*res_wb);
  }()};
  const std::size_t kst_full_cells{workbook_cells(wb)};
  if (kst_full_cells != out.st_cells) {
    std::println("xlsx full pipeline cells {} != {}", kst_full_cells,
                 out.st_cells);
    std::exit(1);
  }
  out.fp_ms_sheets = best_of(st_rounds, [&](double* fp_sink) {
    std::size_t st_rows{0};
    for (std::size_t st_i{0}; st_i < wb.vec_sheets.size(); ++st_i) {
      const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(wb, st_i)};
      if (!res_ws) {
        std::println("parse failed: {}", res_ws.error().str_message);
        std::exit(1);
      }
      st_rows += res_ws->vec_rows.size();
    }
    if (fp_sink != nullptr && st_rows == 0) {
      *fp_sink = 1;
    }
  });

  fn_pool_refill(pool, st_rounds);
  out.fp_ms_seq_open = best_of(st_rounds, [&](double* fp_sink) {
    auto res_seq{cppxls::xlsx::seq_open_owned(fn_pool_take(pool), {})};
    if (!res_seq) {
      std::println("seq open failed: {}", res_seq.error().str_message);
      std::exit(1);
    }
    if (fp_sink != nullptr && res_seq->vec_sheet_parts.empty()) {
      *fp_sink = 1;
    }
  });

  fn_pool_refill(pool, st_rounds);
  out.fp_ms_seq_pass = best_of(st_rounds, [&](double* fp_sink) {
    auto res_seq{cppxls::xlsx::seq_open_owned(fn_pool_take(pool), {})};
    if (!res_seq) {
      std::exit(1);
    }
    std::size_t st_cells{0};
    std::size_t st_chars{0};
    while (true) {
      const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_seq)};
      if (!res_sheet || !res_sheet->has_value()) {
        break;
      }
      while (true) {
        const auto res_cell{cppxls::xlsx::seq_cell_next(*res_seq)};
        if (!res_cell || !res_cell->has_value()) {
          break;
        }
        st_chars += (*res_cell)->str_text.size() +
                    (*res_cell)->str_formula.size();
        ++st_cells;
      }
    }
    if (st_cells != out.st_cells) {
      std::println("seq cells {} != {}", st_cells, out.st_cells);
      std::exit(1);
    }
    if (fp_sink != nullptr && st_chars == static_cast<std::size_t>(-1)) {
      *fp_sink = 1;
    }
  });
  return out;
}

struct XlsTimes {
  double fp_ms_container{0};
  double fp_ms_scan_pass{0};
  double fp_ms_open_full{0};
  double fp_ms_sheets_full{0};
  double fp_ms_open_fast{0};
  std::size_t st_cells{0};
  std::size_t st_ole_bytes{0};
};

auto biff_record_walk(const std::vector<std::byte>& vec_stream)
    -> std::size_t {
  std::size_t st_pos{0};
  std::size_t st_records{0};
  while (st_pos + 4 <= vec_stream.size()) {
    const std::uint16_t ku2_len{
        static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(vec_stream[st_pos + 2]) |
            (static_cast<std::uint16_t>(vec_stream[st_pos + 3]) << 8))};
    st_pos += 4 + ku2_len;
    ++st_records;
  }
  return st_records;
}

auto bench_xls_corpus(CorpusShape e_shape, const CorpusParams& params,
                      std::size_t st_rounds) -> XlsTimes {
  XlsTimes out;
  out.st_cells = corpus_cells(e_shape, params).size();
  auto res_file{make_corpus_xls(e_shape, params)};
  if (!res_file) {
    std::println("corpus xls make failed: {}", res_file.error().str_message);
    std::exit(1);
  }
  CopyPool pool{};
  pool.vec_file = std::move(*res_file);
  fn_pool_refill(pool, st_rounds);
  out.st_ole_bytes = pool.vec_file.size();

  out.fp_ms_container = best_of(st_rounds, [&](double* fp_sink) {
    const auto res_ole{cppxls::ole::open_owned(fn_pool_take(pool))};
    if (!res_ole) {
      std::exit(1);
    }
    const auto res_stream{cppxls::xls::read_workbook_stream(*res_ole)};
    if (!res_stream) {
      std::exit(1);
    }
    if (fp_sink != nullptr && res_stream->empty()) {
      *fp_sink = 1;
    }
  });

  fn_pool_refill(pool, st_rounds);
  out.fp_ms_scan_pass = best_of(st_rounds, [&](double* fp_sink) {
    const auto res_ole{cppxls::ole::open_owned(fn_pool_take(pool))};
    if (!res_ole) {
      std::exit(1);
    }
    const auto res_stream{cppxls::xls::read_workbook_stream(*res_ole)};
    if (!res_stream) {
      std::exit(1);
    }
    const std::size_t st_records{biff_record_walk(*res_stream)};
    if (fp_sink != nullptr && st_records == 0) {
      *fp_sink = 1;
    }
  });

  fn_pool_refill(pool, st_rounds);
  const auto fn_open_tick = [&](cppxls::core::OpenMode e_mode,
                                double* fp_sink) {
    const auto res_wb{cppxls::xls::open_workbook_owned(fn_pool_take(pool), e_mode)};
    if (!res_wb) {
      std::println("xls open failed: {}", res_wb.error().str_message);
      std::exit(1);
    }
    if (fp_sink != nullptr && res_wb->vec_sheets.empty()) {
      *fp_sink = 1;
    }
  };
  out.fp_ms_open_full = best_of(st_rounds, [&](double* fp_sink) {
    fn_open_tick(cppxls::core::OpenMode::eFull, fp_sink);
  });

  fn_pool_refill(pool, st_rounds);
  out.fp_ms_open_fast = best_of(st_rounds, [&](double* fp_sink) {
    fn_open_tick(cppxls::core::OpenMode::eFastRead, fp_sink);
  });

  const cppxls::core::Workbook wb{[&] {
    auto res_wb{cppxls::xls::open_workbook_owned(
        std::vector<std::byte>{pool.vec_file}, cppxls::core::OpenMode::eFull)};
    if (!res_wb) {
      std::exit(1);
    }
    return std::move(*res_wb);
  }()};
  const std::size_t kst_full_cells{workbook_cells(wb)};
  if (kst_full_cells != out.st_cells) {
    std::println("xls full pipeline cells {} != {}", kst_full_cells,
                 out.st_cells);
    std::exit(1);
  }
  out.fp_ms_sheets_full = best_of(st_rounds, [&](double* fp_sink) {
    std::size_t st_rows{0};
    for (std::size_t st_i{0}; st_i < wb.vec_sheets.size(); ++st_i) {
      const auto res_ws{cppxls::xls::parse_worksheet(wb, st_i)};
      if (!res_ws) {
        std::println("xls parse failed: {}", res_ws.error().str_message);
        std::exit(1);
      }
      st_rows += res_ws->vec_rows.size();
    }
    if (fp_sink != nullptr && st_rows == 0) {
      *fp_sink = 1;
    }
  });
  return out;
}

auto print_xlsx(const XlsxTimes& times) -> void {
  const double fp_total{times.fp_ms_open + times.fp_ms_sheets};
  const double fp_xml{times.fp_ms_xml_pass - times.fp_ms_container};
  const double fp_grid{fp_total - times.fp_ms_xml_pass};
  const auto fn_pct = [&](double fp_v) {
    return fp_total > 0 ? 100.0 * fp_v / fp_total : 0.0;
  };
  std::println("  zip {} KB / parts {} KB / {} cells",
               times.st_zip_bytes / 1024, times.st_xml_bytes / 1024,
               times.st_cells);
  std::println("  container (zip cd+inflate+crc) {:8.1f} ms ({:4.1f}%)",
               times.fp_ms_container, fn_pct(times.fp_ms_container));
  std::println("  xml scan  (tag-level drain)     {:8.1f} ms ({:4.1f}%)",
               fp_xml, fn_pct(fp_xml));
  std::println("  grid+sem  (full - xml pass)     {:8.1f} ms ({:4.1f}%)",
               fp_grid, fn_pct(fp_grid));
  std::println("  full total  open {:8.1f} + sheets {:8.1f} = {:8.1f} ms",
               times.fp_ms_open, times.fp_ms_sheets, fp_total);
  const double fp_seq_cells{times.fp_ms_seq_pass - times.fp_ms_seq_open};
  std::println("  seq total    open {:8.1f} + cells {:8.1f} = {:8.1f} ms",
               times.fp_ms_seq_open, fp_seq_cells, times.fp_ms_seq_pass);
  if (times.fp_ms_seq_pass > 0) {
    std::println("  full/seq speedup {:.2f}x", fp_total / times.fp_ms_seq_pass);
  }
}

auto print_xls(const XlsTimes& times) -> void {
  const double fp_total{times.fp_ms_open_full + times.fp_ms_sheets_full};
  const double fp_scan{times.fp_ms_scan_pass - times.fp_ms_container};
  const double fp_grid{fp_total - times.fp_ms_scan_pass};
  const auto fn_pct = [&](double fp_v) {
    return fp_total > 0 ? 100.0 * fp_v / fp_total : 0.0;
  };
  std::println("  ole {} KB / {} cells", times.st_ole_bytes / 1024,
               times.st_cells);
  std::println("  container (ole fat+stream)    {:8.1f} ms ({:4.1f}%)",
               times.fp_ms_container, fn_pct(times.fp_ms_container));
  std::println("  biff scan (record hdr walk)   {:8.1f} ms ({:4.1f}%)",
               fp_scan, fn_pct(fp_scan));
  std::println("  grid+sem  (full - scan pass)  {:8.1f} ms ({:4.1f}%)",
               fp_grid, fn_pct(fp_grid));
  std::println("  full total  open {:8.1f} + sheets {:8.1f} = {:8.1f} ms",
               times.fp_ms_open_full, times.fp_ms_sheets_full, fp_total);
  std::println("  fast open  {:8.1f} ms", times.fp_ms_open_fast);
}

auto parse_rounds(std::string_view str_arg) -> int {
  int i_v{0};
  const auto res_num{std::from_chars(str_arg.data(),
                                     std::to_address(str_arg.end()), i_v)};
  if (res_num.ec != std::errc{} ||
      res_num.ptr != std::to_address(str_arg.end()) || i_v < 1) {
    return 3;
  }
  return i_v;
}

}

auto main(int argc, char** argv) -> int {
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(argc, argv)};
  const std::size_t kst_rounds{argc > 1
                                   ? static_cast<std::size_t>(parse_rounds(
                                         vec_args[1]))
                                   : std::size_t{3}};
  std::println("rounds {} (min of N after 1 warmup)", kst_rounds);
  for (const CorpusShape e_shape : karr_shapes) {
    for (const CorpusScale e_scale : karr_scales) {
      const CorpusParams params_x{corpus_params(e_shape, e_scale, true)};
      std::println("[xlsx {} {}]", shape_name(e_shape), scale_name(e_scale));
      print_xlsx(bench_xlsx_corpus(e_shape, params_x, kst_rounds));
    }
  }
  for (const CorpusShape e_shape : karr_shapes) {
    for (const CorpusScale e_scale : karr_scales) {
      const CorpusParams params_x{corpus_params(e_shape, e_scale, false)};
      std::println("[xls {} {}]", shape_name(e_shape), scale_name(e_scale));
      print_xls(bench_xls_corpus(e_shape, params_x, kst_rounds));
    }
  }

  const std::vector<std::byte> vec_salt(16, std::byte{0x41});
  const auto tk0{now_ms()};
  for (int i{0}; i < 3; ++i) {
    const auto res_key{cppxls::core::ooxml_agile_key(
        vec_salt, "SHA512", 100000, 256, vec_salt, "bench-pw")};
    if (!res_key) {
      std::println("agile key failed: {}", res_key.error().str_message);
      std::exit(1);
    }
  }
  const auto tk1{now_ms()};
  std::println("agile kdf spin=100000: {:.1f} ms/run", (tk1 - tk0) / 3);
  return 0;
}
