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

constexpr std::array<CorpusShape, 4> kArrShapes{
    CorpusShape::kDense, CorpusShape::kSst, CorpusShape::kSparse,
    CorpusShape::kRich};
constexpr std::array<CorpusScale, 3> kArrScales{
    CorpusScale::kS, CorpusScale::kM, CorpusScale::kL};
constexpr std::array<std::string_view, 4> kArrShapeNames{"dense", "sst",
                                                         "sparse", "rich"};
constexpr std::array<std::string_view, 3> kArrScaleNames{"S", "M", "L"};

auto shape_name(CorpusShape e_shape) -> std::string_view {
  return kArrShapeNames[static_cast<std::size_t>(e_shape)];
}

auto scale_name(CorpusScale e_scale) -> std::string_view {
  return kArrScaleNames[static_cast<std::size_t>(e_scale)];
}

auto now_ms() -> double {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

template <typename Fn>
auto best_of(std::size_t st_rounds, Fn fn_tick) -> double {
  fn_tick(nullptr);
  double fp8_best{std::numeric_limits<double>::max()};
  for (std::size_t st_r{0}; st_r < st_rounds; ++st_r) {
    double fp8_sink{0};
    const double fp8_t0{now_ms()};
    fn_tick(&fp8_sink);
    const double fp8_t1{now_ms()};
    if (fp8_sink >= 0 && fp8_t1 - fp8_t0 < fp8_best) {
      fp8_best = fp8_t1 - fp8_t0;
    }
  }
  return fp8_best;
}

struct CopyPool {
  std::vector<std::byte> vec_file{};
  std::vector<std::vector<std::byte>> vec_copies{};
  std::size_t st_next{0};
};

auto fn_pool_refill(CopyPool& pool_target, std::size_t st_rounds) -> void {
  pool_target.vec_copies.assign(st_rounds + 1, pool_target.vec_file);
  pool_target.st_next = 0;
}

[[nodiscard]] auto fn_pool_take(CopyPool& pool_target)
    -> std::vector<std::byte> {
  if (pool_target.st_next >= pool_target.vec_copies.size()) {
    std::println("copy pool exhausted");
    std::exit(1);
  }
  return std::move(pool_target.vec_copies[pool_target.st_next++]);
}

struct XlsxTimes {
  double fp8_ms_container{0};
  double fp8_ms_xml_pass{0};
  double fp8_ms_open{0};
  double fp8_ms_sheets{0};
  double fp8_ms_seq_open{0};
  double fp8_ms_seq_pass{0};
  double fp8_ms_ro_open{0};
  double fp8_ms_ro_pass{0};
  std::size_t st_cells{0};
  std::size_t st_zip_bytes{0};
  std::size_t st_xml_bytes{0};
};

auto zip_entries_bytes(const cppxls::xlsx::ZipFile& zf_source) -> std::size_t {
  std::size_t st_bytes{0};
  for (const cppxls::xlsx::ZipEntry& entry_cur : zf_source.vec_entries) {
    const auto res_part{cppxls::xlsx::zip_read(zf_source, entry_cur)};
    if (!res_part) {
      std::println("zip read failed: {}", res_part.error().str_message);
      std::exit(1);
    }
    st_bytes += res_part->size();
  }
  return st_bytes;
}

auto workbook_cells(const cppxls::core::Workbook& wb_source) -> std::size_t {
  std::size_t st_cells{0};
  for (std::size_t st_i{0}; st_i < wb_source.vec_sheets.size(); ++st_i) {
    const auto res_ws{wb_source.b_xlsx
                          ? cppxls::xlsx::parse_xlsx_worksheet(wb_source, st_i)
                          : cppxls::xls::parse_worksheet(wb_source, st_i)};
    if (!res_ws) {
      std::println("full pipeline parse failed: {}",
                   res_ws.error().str_message);
      std::exit(1);
    }
    for (const cppxls::core::RowData& row_cur : res_ws->vec_rows) {
      st_cells += row_cur.vec_cells.size();
    }
  }
  return st_cells;
}

auto bench_xlsx_corpus(CorpusShape e_shape, const CorpusParams& params_source,
                       std::size_t st_rounds) -> XlsxTimes {
  XlsxTimes xlsx_out{};
  xlsx_out.st_cells = corpus_cells(e_shape, params_source).size();
  CopyPool pool_out{};
  pool_out.vec_file = make_corpus_xlsx(e_shape, params_source);
  fn_pool_refill(pool_out, st_rounds);
  xlsx_out.st_zip_bytes = pool_out.vec_file.size();

  xlsx_out.fp8_ms_container = best_of(st_rounds, [&](double* p_sink) {
    auto res_zf{cppxls::xlsx::zip_open_owned(fn_pool_take(pool_out))};
    if (!res_zf) {
      std::println("zip open failed: {}", res_zf.error().str_message);
      std::exit(1);
    }
    const std::size_t st_bytes{zip_entries_bytes(*res_zf)};
    xlsx_out.st_xml_bytes = st_bytes;
    if (p_sink != nullptr && st_bytes == 0) {
      *p_sink = 1;
    }
  });

  fn_pool_refill(pool_out, st_rounds);
  xlsx_out.fp8_ms_xml_pass = best_of(st_rounds, [&](double* p_sink) {
    auto res_zf{cppxls::xlsx::zip_open_owned(fn_pool_take(pool_out))};
    if (!res_zf) {
      std::exit(1);
    }
    std::size_t st_nodes{0};
    for (const cppxls::xlsx::ZipEntry& entry_cur : res_zf->vec_entries) {
      const auto res_part{cppxls::xlsx::zip_read(*res_zf, entry_cur)};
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
        if (*res_kind == cppxls::core::XmlKind::kEnd) {
          break;
        }
        ++st_nodes;
      }
    }
    if (p_sink != nullptr && st_nodes == 0) {
      *p_sink = 1;
    }
  });

  fn_pool_refill(pool_out, st_rounds);
  xlsx_out.fp8_ms_open = best_of(st_rounds, [&](double* p_sink) {
    auto res_wb{cppxls::xlsx::open_xlsx_owned(
        fn_pool_take(pool_out), cppxls::core::OpenMode::kFull, {})};
    if (!res_wb) {
      std::println("open failed: {}", res_wb.error().str_message);
      std::exit(1);
    }
    if (p_sink != nullptr && res_wb->vec_sheets.empty()) {
      *p_sink = 1;
    }
  });

  const cppxls::core::Workbook wb_open{[&] {
    auto res_wb{
        cppxls::xlsx::open_xlsx_owned(std::vector<std::byte>{pool_out.vec_file},
                                      cppxls::core::OpenMode::kFull, {})};
    if (!res_wb) {
      std::exit(1);
    }
    return std::move(*res_wb);
  }()};
  const std::size_t st_full_cells{workbook_cells(wb_open)};
  if (st_full_cells != xlsx_out.st_cells) {
    std::println("xlsx full pipeline cells {} != {}", st_full_cells,
                 xlsx_out.st_cells);
    std::exit(1);
  }
  xlsx_out.fp8_ms_sheets = best_of(st_rounds, [&](double* p_sink) {
    std::size_t st_rows{0};
    for (std::size_t st_i{0}; st_i < wb_open.vec_sheets.size(); ++st_i) {
      const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(wb_open, st_i)};
      if (!res_ws) {
        std::println("parse failed: {}", res_ws.error().str_message);
        std::exit(1);
      }
      st_rows += res_ws->vec_rows.size();
    }
    if (p_sink != nullptr && st_rows == 0) {
      *p_sink = 1;
    }
  });

  fn_pool_refill(pool_out, st_rounds);
  xlsx_out.fp8_ms_seq_open = best_of(st_rounds, [&](double* p_sink) {
    auto res_seq{cppxls::xlsx::seq_open_owned(fn_pool_take(pool_out), {})};
    if (!res_seq) {
      std::println("seq open failed: {}", res_seq.error().str_message);
      std::exit(1);
    }
    if (p_sink != nullptr && res_seq->vec_sheet_parts.empty()) {
      *p_sink = 1;
    }
  });

  fn_pool_refill(pool_out, st_rounds);
  xlsx_out.fp8_ms_seq_pass = best_of(st_rounds, [&](double* p_sink) {
    auto res_seq{cppxls::xlsx::seq_open_owned(fn_pool_take(pool_out), {})};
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
    if (st_cells != xlsx_out.st_cells) {
      std::println("seq cells {} != {}", st_cells, xlsx_out.st_cells);
      std::exit(1);
    }
    if (p_sink != nullptr && st_chars == static_cast<std::size_t>(-1)) {
      *p_sink = 1;
    }
  });

  fn_pool_refill(pool_out, st_rounds);
  xlsx_out.fp8_ms_ro_open = best_of(st_rounds, [&](double* p_sink) {
    auto res_ro{
        cppxls::xlsx::readonly_open_owned(fn_pool_take(pool_out), {})};
    if (!res_ro) {
      std::println("readonly open failed: {}",
                   res_ro.error().str_message);
      std::exit(1);
    }
    if (p_sink != nullptr && res_ro->stream_pkg.vec_sheet_parts.empty()) {
      *p_sink = 1;
    }
  });

  fn_pool_refill(pool_out, st_rounds);
  xlsx_out.fp8_ms_ro_pass = best_of(st_rounds, [&](double* p_sink) {
    auto res_ro{
        cppxls::xlsx::readonly_open_owned(fn_pool_take(pool_out), {})};
    if (!res_ro) {
      std::exit(1);
    }
    std::size_t st_cells{0};
    std::size_t st_chars{0};
    const auto res_consume{cppxls::xlsx::readonly_consume(
        *res_ro,
        [&](std::size_t, std::string_view,
            const cppxls::xlsx::SeqCell& scell_cur) {
          st_chars += scell_cur.str_text.size() + scell_cur.str_formula.size();
          ++st_cells;
          return true;
        })};
    if (!res_consume || st_cells != xlsx_out.st_cells) {
      std::println("readonly cells {} != {}", st_cells, xlsx_out.st_cells);
      std::exit(1);
    }
    if (p_sink != nullptr && st_chars == static_cast<std::size_t>(-1)) {
      *p_sink = 1;
    }
  });
  return xlsx_out;
}

struct XlsTimes {
  double fp8_ms_container{0};
  double fp8_ms_scan_pass{0};
  double fp8_ms_open_full{0};
  double fp8_ms_sheets_full{0};
  double fp8_ms_open_fast{0};
  std::size_t st_cells{0};
  std::size_t st_ole_bytes{0};
};

auto biff_record_walk(const std::vector<std::byte>& vec_stream)
    -> std::size_t {
  std::size_t st_pos{0};
  std::size_t st_records{0};
  while (st_pos + 4 <= vec_stream.size()) {
    const std::uint16_t u2_len{
        static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(vec_stream[st_pos + 2]) |
            (static_cast<std::uint16_t>(vec_stream[st_pos + 3]) << 8))};
    st_pos += 4 + u2_len;
    ++st_records;
  }
  return st_records;
}

auto bench_xls_corpus(CorpusShape e_shape, const CorpusParams& params_source,
                      std::size_t st_rounds) -> XlsTimes {
  XlsTimes xls_out{};
  xls_out.st_cells = corpus_cells(e_shape, params_source).size();
  auto res_file{make_corpus_xls(e_shape, params_source)};
  if (!res_file) {
    std::println("corpus xls make failed: {}", res_file.error().str_message);
    std::exit(1);
  }
  CopyPool pool_out{};
  pool_out.vec_file = std::move(*res_file);
  fn_pool_refill(pool_out, st_rounds);
  xls_out.st_ole_bytes = pool_out.vec_file.size();

  xls_out.fp8_ms_container = best_of(st_rounds, [&](double* p_sink) {
    const auto res_ole{cppxls::ole::open_owned(fn_pool_take(pool_out))};
    if (!res_ole) {
      std::exit(1);
    }
    const auto res_stream{cppxls::xls::read_workbook_stream(*res_ole)};
    if (!res_stream) {
      std::exit(1);
    }
    if (p_sink != nullptr && res_stream->empty()) {
      *p_sink = 1;
    }
  });

  fn_pool_refill(pool_out, st_rounds);
  xls_out.fp8_ms_scan_pass = best_of(st_rounds, [&](double* p_sink) {
    const auto res_ole{cppxls::ole::open_owned(fn_pool_take(pool_out))};
    if (!res_ole) {
      std::exit(1);
    }
    const auto res_stream{cppxls::xls::read_workbook_stream(*res_ole)};
    if (!res_stream) {
      std::exit(1);
    }
    const std::size_t st_records{biff_record_walk(*res_stream)};
    if (p_sink != nullptr && st_records == 0) {
      *p_sink = 1;
    }
  });

  fn_pool_refill(pool_out, st_rounds);
  const auto fn_open_tick = [&](cppxls::core::OpenMode e_mode, double* p_sink) {
    const auto res_wb{
        cppxls::xls::open_workbook_owned(fn_pool_take(pool_out), e_mode)};
    if (!res_wb) {
      std::println("xls open failed: {}", res_wb.error().str_message);
      std::exit(1);
    }
    if (p_sink != nullptr && res_wb->vec_sheets.empty()) {
      *p_sink = 1;
    }
  };
  xls_out.fp8_ms_open_full = best_of(st_rounds, [&](double* p_sink) {
    fn_open_tick(cppxls::core::OpenMode::kFull, p_sink);
  });

  fn_pool_refill(pool_out, st_rounds);
  xls_out.fp8_ms_open_fast = best_of(st_rounds, [&](double* p_sink) {
    fn_open_tick(cppxls::core::OpenMode::kFastRead, p_sink);
  });

  const cppxls::core::Workbook wb_open{[&] {
    auto res_wb{cppxls::xls::open_workbook_owned(
        std::vector<std::byte>{pool_out.vec_file},
        cppxls::core::OpenMode::kFull)};
    if (!res_wb) {
      std::exit(1);
    }
    return std::move(*res_wb);
  }()};
  const std::size_t st_full_cells{workbook_cells(wb_open)};
  if (st_full_cells != xls_out.st_cells) {
    std::println("xls full pipeline cells {} != {}", st_full_cells,
                 xls_out.st_cells);
    std::exit(1);
  }
  xls_out.fp8_ms_sheets_full = best_of(st_rounds, [&](double* p_sink) {
    std::size_t st_rows{0};
    for (std::size_t st_i{0}; st_i < wb_open.vec_sheets.size(); ++st_i) {
      const auto res_ws{cppxls::xls::parse_worksheet(wb_open, st_i)};
      if (!res_ws) {
        std::println("xls parse failed: {}", res_ws.error().str_message);
        std::exit(1);
      }
      st_rows += res_ws->vec_rows.size();
    }
    if (p_sink != nullptr && st_rows == 0) {
      *p_sink = 1;
    }
  });
  return xls_out;
}

auto print_xlsx(const XlsxTimes& xlsx_times) -> void {
  const double fp8_total{xlsx_times.fp8_ms_open + xlsx_times.fp8_ms_sheets};
  const double fp8_xml{xlsx_times.fp8_ms_xml_pass -
                       xlsx_times.fp8_ms_container};
  const double fp8_grid{fp8_total - xlsx_times.fp8_ms_xml_pass};
  const auto fn_pct = [&](double fp8_v) {
    return fp8_total > 0 ? 100.0 * fp8_v / fp8_total : 0.0;
  };
  std::println("  zip {} KB / parts {} KB / {} cells",
               xlsx_times.st_zip_bytes / 1024, xlsx_times.st_xml_bytes / 1024,
               xlsx_times.st_cells);
  std::println("  container (zip cd+inflate+crc) {:8.1f} ms ({:4.1f}%)",
               xlsx_times.fp8_ms_container,
               fn_pct(xlsx_times.fp8_ms_container));
  std::println("  xml scan  (tag-level drain)     {:8.1f} ms ({:4.1f}%)",
               fp8_xml, fn_pct(fp8_xml));
  std::println("  grid+sem  (full - xml pass)     {:8.1f} ms ({:4.1f}%)",
               fp8_grid, fn_pct(fp8_grid));
  std::println("  full total  open {:8.1f} + sheets {:8.1f} = {:8.1f} ms",
               xlsx_times.fp8_ms_open, xlsx_times.fp8_ms_sheets, fp8_total);
  const double fp8_seq_cells{xlsx_times.fp8_ms_seq_pass -
                             xlsx_times.fp8_ms_seq_open};
  std::println("  seq total    open {:8.1f} + cells {:8.1f} = {:8.1f} ms",
               xlsx_times.fp8_ms_seq_open, fp8_seq_cells,
               xlsx_times.fp8_ms_seq_pass);
  const double fp8_ro_cells{xlsx_times.fp8_ms_ro_pass -
                            xlsx_times.fp8_ms_ro_open};
  std::println("  ro total     open {:8.1f} + cells {:8.1f} = {:8.1f} ms",
               xlsx_times.fp8_ms_ro_open, fp8_ro_cells,
               xlsx_times.fp8_ms_ro_pass);
  if (xlsx_times.fp8_ms_seq_pass > 0) {
    std::println("  full/seq speedup {:.2f}x",
                 fp8_total / xlsx_times.fp8_ms_seq_pass);
  }
  if (xlsx_times.fp8_ms_ro_pass > 0) {
    std::println("  full/ro speedup {:.2f}x",
                 fp8_total / xlsx_times.fp8_ms_ro_pass);
  }
}

auto print_xls(const XlsTimes& xls_times) -> void {
  const double fp8_total{xls_times.fp8_ms_open_full +
                         xls_times.fp8_ms_sheets_full};
  const double fp8_scan{xls_times.fp8_ms_scan_pass -
                        xls_times.fp8_ms_container};
  const double fp8_grid{fp8_total - xls_times.fp8_ms_scan_pass};
  const auto fn_pct = [&](double fp8_v) {
    return fp8_total > 0 ? 100.0 * fp8_v / fp8_total : 0.0;
  };
  std::println("  ole {} KB / {} cells", xls_times.st_ole_bytes / 1024,
               xls_times.st_cells);
  std::println("  container (ole fat+stream)    {:8.1f} ms ({:4.1f}%)",
               xls_times.fp8_ms_container, fn_pct(xls_times.fp8_ms_container));
  std::println("  biff scan (record hdr walk)   {:8.1f} ms ({:4.1f}%)",
               fp8_scan, fn_pct(fp8_scan));
  std::println("  grid+sem  (full - scan pass)  {:8.1f} ms ({:4.1f}%)",
               fp8_grid, fn_pct(fp8_grid));
  std::println("  full total  open {:8.1f} + sheets {:8.1f} = {:8.1f} ms",
               xls_times.fp8_ms_open_full, xls_times.fp8_ms_sheets_full,
               fp8_total);
  std::println("  fast open  {:8.1f} ms", xls_times.fp8_ms_open_fast);
}

auto parse_rounds(std::string_view str_arg) -> int {
  int i4_v{0};
  const auto res_num{
      std::from_chars(str_arg.data(), std::to_address(str_arg.end()), i4_v)};
  if (res_num.ec != std::errc{} ||
      res_num.ptr != std::to_address(str_arg.end()) || i4_v < 1) {
    return 3;
  }
  return i4_v;
}

}

auto main(int i4_argc, char** p_argv) -> int {
  const std::vector<std::string_view> vec_args{
      cppxls::test::fn_args(i4_argc, p_argv)};
  const std::size_t st_rounds{i4_argc > 1
                                   ? static_cast<std::size_t>(parse_rounds(
                                         vec_args[1]))
                                   : std::size_t{3}};
  std::println("rounds {} (min of N after 1 warmup)", st_rounds);
  for (const CorpusShape e_shape : kArrShapes) {
    for (const CorpusScale e_scale : kArrScales) {
      const CorpusParams params_x{corpus_params(e_shape, e_scale, true)};
      std::println("[xlsx {} {}]", shape_name(e_shape), scale_name(e_scale));
      print_xlsx(bench_xlsx_corpus(e_shape, params_x, st_rounds));
    }
  }
  for (const CorpusShape e_shape : kArrShapes) {
    for (const CorpusScale e_scale : kArrScales) {
      const CorpusParams params_x{corpus_params(e_shape, e_scale, false)};
      std::println("[xls {} {}]", shape_name(e_shape), scale_name(e_scale));
      print_xls(bench_xls_corpus(e_shape, params_x, st_rounds));
    }
  }

  const std::vector<std::byte> vec_salt(16, std::byte{0x41});
  const auto fp8_tk0{now_ms()};
  for (int i4_i{0}; i4_i < 3; ++i4_i) {
    const auto res_key{cppxls::core::ooxml_agile_key(
        vec_salt, "SHA512", 100000, 256, vec_salt, "bench-pw")};
    if (!res_key) {
      std::println("agile key failed: {}", res_key.error().str_message);
      std::exit(1);
    }
  }
  const auto fp8_tk1{now_ms()};
  std::println("agile kdf spin=100000: {:.1f} ms/run", (fp8_tk1 - fp8_tk0) / 3);
  return 0;
}
