import std;
import cppxls.core;
import cppxls.ole;
import cppxls.xls;
import cppxls.xlsx;
import cppxls.test.fixture;
import cppxls.test.corpus;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

namespace {

auto fn_u2_le(std::span<const std::byte> sp_in, std::size_t st_pos)
    -> std::uint16_t {
  return static_cast<std::uint16_t>(
      static_cast<std::uint16_t>(sp_in[st_pos]) |
      (static_cast<std::uint16_t>(sp_in[st_pos + 1]) << 8));
}

auto fn_corpus_sst_shape(const cppxls::test::CorpusParams& params_xls,
                         bool b_rich, std::size_t st_refs,
                         const std::vector<std::string>& vec_sst,
                         const std::vector<std::byte>& vec_ole) -> bool {
  auto res_ole{cppxls::ole::open_buffer(vec_ole)};
  if (!res_ole) {
    std::println("corpus sst shape: ole open failed: {}",
                 res_ole.error().str_message);
    return false;
  }
  auto res_stream{cppxls::xls::read_workbook_stream(*res_ole)};
  if (!res_stream) {
    std::println("corpus sst shape: stream failed: {}",
                 res_stream.error().str_message);
    return false;
  }
  const std::span<const std::byte> sp_stream{*res_stream};
  std::vector<std::byte> vec_flat{};
  std::size_t st_pos{0};
  std::size_t st_recs{0};
  std::size_t st_max_body{0};
  bool b_chain{false};
  while (st_pos + 4 <= sp_stream.size()) {
    const std::uint16_t u2_id{fn_u2_le(sp_stream, st_pos)};
    const std::uint16_t u2_len{fn_u2_le(sp_stream, st_pos + 2)};
    st_pos += 4;
    if (st_pos + u2_len > sp_stream.size()) {
      break;
    }
    if (u2_id == kU2RecSst || (b_chain && u2_id == kU2RecContinue)) {
      b_chain = true;
      ++st_recs;
      st_max_body = std::max(st_max_body, static_cast<std::size_t>(u2_len));
      vec_flat.insert(vec_flat.end(), sp_stream.begin() + st_pos,
                      sp_stream.begin() + st_pos + u2_len);
    } else {
      b_chain = false;
    }
    st_pos += u2_len;
  }
  if (vec_sst.empty()) {
    if (st_recs != 0) {
      std::println("corpus sst shape: unexpected sst records {}", st_recs);
      return false;
    }
    return true;
  }
  if (st_recs < 2 || st_max_body > kStRecBodyMax) {
    std::println("corpus sst shape: records {} max body {}", st_recs,
                 st_max_body);
    return false;
  }
  const std::span<const std::byte> sp_flat{vec_flat};
  const std::uint32_t u4_total{
      static_cast<std::uint32_t>(fn_u2_le(sp_flat, 0)) |
      (static_cast<std::uint32_t>(fn_u2_le(sp_flat, 2)) << 16)};
  const std::uint32_t u4_unique{
      static_cast<std::uint32_t>(fn_u2_le(sp_flat, 4)) |
      (static_cast<std::uint32_t>(fn_u2_le(sp_flat, 6)) << 16)};
  if (u4_total != st_refs || u4_unique != vec_sst.size()) {
    std::println("corpus sst shape: total {} unique {} want {} {}", u4_total,
                 u4_unique, st_refs, vec_sst.size());
    return false;
  }
  std::size_t st_off{8};
  for (std::size_t st_i{0}; st_i < vec_sst.size(); ++st_i) {
    if (st_off + 3 > sp_flat.size()) {
      std::println("corpus sst shape: entry {} header truncated", st_i);
      return false;
    }
    const std::uint16_t u2_cch{fn_u2_le(sp_flat, st_off)};
    const std::uint8_t u1_flags{static_cast<std::uint8_t>(sp_flat[st_off + 2])};
    st_off += 3;
    if ((u1_flags & 0x05) != 0 || ((u1_flags & 0x08) != 0) != b_rich) {
      std::println("corpus sst shape: entry {} flags {:#x} want compressed",
                   st_i, static_cast<unsigned>(u1_flags));
      return false;
    }
    if (b_rich) {
      if (st_off + 2 > sp_flat.size() ||
          fn_u2_le(sp_flat, st_off) != params_xls.st_runs) {
        std::println("corpus sst shape: entry {} runs mismatch", st_i);
        return false;
      }
      st_off += 2;
    }
    if (u2_cch != vec_sst[st_i].size() || st_off + u2_cch > sp_flat.size()) {
      std::println("corpus sst shape: entry {} cch {} want {}", st_i, u2_cch,
                   vec_sst[st_i].size());
      return false;
    }
    for (std::size_t st_c{0}; st_c < u2_cch; ++st_c) {
      if (sp_flat[st_off + st_c] !=
          static_cast<std::byte>(vec_sst[st_i][st_c])) {
        std::println("corpus sst shape: entry {} char {} mismatch", st_i, st_c);
        return false;
      }
    }
    st_off += u2_cch;
    if (b_rich) {
      const std::size_t st_run_len{vec_sst[st_i].size() / params_xls.st_runs};
      for (std::size_t st_r{0}; st_r < params_xls.st_runs; ++st_r) {
        if (st_off + 4 > sp_flat.size() ||
            fn_u2_le(sp_flat, st_off) != st_r * st_run_len ||
            fn_u2_le(sp_flat, st_off + 2) != 1) {
          std::println("corpus sst shape: entry {} run {} mismatch", st_i,
                       st_r);
          return false;
        }
        st_off += 4;
      }
    }
  }
  if (st_off != sp_flat.size()) {
    std::println("corpus sst shape: trailing {} bytes",
                 sp_flat.size() - st_off);
    return false;
  }
  return true;
}

}

auto case_bench_corpus() -> int {
  using cppxls::test::CorpusParams;
  using cppxls::test::CorpusScale;
  using cppxls::test::CorpusShape;
  using cppxls::test::corpus_cells;
  using cppxls::test::corpus_num_text;
  using cppxls::test::corpus_params;
  using cppxls::test::corpus_strings;
  using cppxls::test::make_corpus_xls;
  using cppxls::test::make_corpus_xlsx;

  {
    using cppxls::test::corpus_xl_entry;
    const auto fn_bytes = [](std::initializer_list<std::uint8_t> vec_v) {
      std::vector<std::byte> vec_out{};
      for (const std::uint8_t u1_v : vec_v) {
        vec_out.push_back(std::byte{u1_v});
      }
      return vec_out;
    };
    const std::vector<std::byte> vec_cjk{
        corpus_xl_entry("\xE4\xB8\xAD\xC2\xA5", 0)};
    const std::vector<std::byte> vec_mixed{
        corpus_xl_entry("a\xC3\xA9\xE4\xB8\xAD", 2)};
    const auto fn_hex_of = [](const std::vector<std::byte>& vec_v) {
      return fn_xl_hex(std::string{
          reinterpret_cast<const char*>(vec_v.data()), vec_v.size()});
    };
    if (vec_cjk != fn_bytes({0x02, 0x00, 0x01, 0x2D, 0x4E, 0xA5, 0x00}) ||
        vec_mixed !=
            fn_bytes({0x03, 0x00, 0x09, 0x02, 0x00, 0x61, 0x00, 0xE9, 0x00,
                      0x2D, 0x4E, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01,
                      0x00})) {
      std::println("corpus xl entry: non latin-1 fallback wrong: [{}] [{}]",
                   fn_hex_of(vec_cjk), fn_hex_of(vec_mixed));
      return 1;
    }
  }

  const std::array<CorpusScale, 2> arr_scales{CorpusScale::kS, CorpusScale::kM};
  const std::array<CorpusShape, 4> arr_shapes{
      CorpusShape::kDense, CorpusShape::kSst, CorpusShape::kSparse,
      CorpusShape::kRich};
  for (const CorpusScale e_scale : arr_scales) {
    for (const CorpusShape e_shape : arr_shapes) {
      const auto fn_tag = [&] {
        return std::format("corpus {} {}", static_cast<int>(e_scale),
                           static_cast<int>(e_shape));
      };
      const CorpusParams params_cur{corpus_params(e_shape, e_scale, true)};
      const bool b_rich{e_shape == CorpusShape::kRich};
      const std::vector<std::string> vec_sst{
          params_cur.st_unique > 0 ? corpus_strings(params_cur, b_rich)
                                   : std::vector<std::string>{}};
      const std::vector<cppxls::test::CorpusCell> vec_cells{
          corpus_cells(e_shape, params_cur)};
      const auto fn_expect_text =
          [&](const cppxls::test::CorpusCell& ccell_source) {
            return vec_sst[ccell_source.st_sst];
          };

      auto res_wb_x{open_xlsx_wb(make_corpus_xlsx(e_shape, params_cur))};
      if (!res_wb_x) {
        return 1;
      }
      const cppxls::core::Workbook wb_x{std::move(*res_wb_x)};
      const auto res_x{cppxls::xlsx::parse_xlsx_worksheet(wb_x, 0)};
      if (!res_x) {
        std::println("{}: xlsx parse failed: {}", fn_tag(),
                     res_x.error().str_message);
        return 1;
      }
      std::size_t st_x_cells{0};
      for (const cppxls::core::RowData& row_cur : res_x->vec_rows) {
        st_x_cells += row_cur.vec_cells.size();
      }
      if (st_x_cells != vec_cells.size() ||
          res_x->vec_rows.size() != vec_cells.back().u4_row + 1) {
        std::println("{}: xlsx cells {} (want {}) rows {} (want {})",
                     fn_tag(), st_x_cells, vec_cells.size(),
                     res_x->vec_rows.size(), vec_cells.back().u4_row + 1);
        return 1;
      }
      const auto& ccell_first{vec_cells.front()};
      const auto& ccell_last{vec_cells.back()};
      const cppxls::core::Cell* p_x_first{
          sheet_cell(*res_x, ccell_first.u4_row, ccell_first.u4_col)};
      const cppxls::core::Cell* p_x_last{
          sheet_cell(*res_x, ccell_last.u4_row, ccell_last.u4_col)};
      if (p_x_first == nullptr || p_x_last == nullptr) {
        std::println("{}: xlsx first/last cell missing", fn_tag());
        return 1;
      }
      const std::string str_x_first{
          cppxls::core::cell_text(wb_x, *p_x_first).str_value};
      const std::string str_x_last{
          cppxls::core::cell_text(wb_x, *p_x_last).str_value};
      if (ccell_first.b_text) {
        if (str_x_first != fn_expect_text(ccell_first) ||
            str_x_last != fn_expect_text(ccell_last)) {
          std::println("{}: xlsx text wrong: [{}] [{}]",
                       fn_tag(), str_x_first, str_x_last);
          return 1;
        }
      } else if (p_x_first->fp8_value != ccell_first.fp8_value ||
                 p_x_last->fp8_value != ccell_last.fp8_value) {
        std::println("{}: xlsx value wrong: {} {}",
                     fn_tag(), p_x_first->fp8_value,
                     p_x_last->fp8_value);
        return 1;
      }

      const std::vector<std::byte> vec_xlsx{
          make_corpus_xlsx(e_shape, params_cur)};
      auto res_seq{cppxls::xlsx::seq_open_buffer(vec_xlsx, {})};
      if (!res_seq) {
        std::println("{}: seq open failed: {}",
                     fn_tag(), res_seq.error().str_message);
        return 1;
      }
      std::size_t st_seq_cells{0};
      std::string str_seq_first{};
      std::string str_seq_last{};
      double fp8_seq_first{0.0};
      double fp8_seq_last{0.0};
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
          const cppxls::xlsx::SeqCell& scell_cur{**res_cell};
          if (st_seq_cells == 0) {
            str_seq_first = std::string{scell_cur.str_text};
            fp8_seq_first = scell_cur.fp8_value;
          }
          str_seq_last = std::string{scell_cur.str_text};
          fp8_seq_last = scell_cur.fp8_value;
          ++st_seq_cells;
        }
      }
      if (st_seq_cells != vec_cells.size()) {
        std::println("{}: seq cells {} (want {})",
                     fn_tag(), st_seq_cells, vec_cells.size());
        return 1;
      }
      if ((ccell_first.b_text &&
           (str_seq_first != fn_expect_text(ccell_first) ||
            str_seq_last != fn_expect_text(ccell_last))) ||
          (!ccell_first.b_text && (fp8_seq_first != ccell_first.fp8_value ||
                                   fp8_seq_last != ccell_last.fp8_value))) {
        std::println(
            "{}: seq first/last mismatch: [{}] (want {}) v={} (want {})",
            fn_tag(), str_seq_first,
            ccell_first.b_text ? fn_expect_text(ccell_first) : std::string{"-"},
            fp8_seq_first, ccell_first.fp8_value);
        return 1;
      }

      auto res_ro{cppxls::xlsx::readonly_open_buffer(vec_xlsx, {})};
      if (!res_ro) {
        std::println("{}: readonly open failed: {}", fn_tag(),
                     res_ro.error().str_message);
        return 1;
      }
      cppxls::xlsx::ReadOnlyCursor rocur_state{};
      std::vector<cppxls::xlsx::SeqCell> vec_ro{};
      while (true) {
        const auto res_ro_sheet{
            cppxls::xlsx::readonly_sheet_next(*res_ro, rocur_state)};
        if (!res_ro_sheet) {
          std::println("{}: readonly sheet failed: {}", fn_tag(),
                       res_ro_sheet.error().str_message);
          return 1;
        }
        if (!*res_ro_sheet) {
          break;
        }
        vec_ro.insert(vec_ro.end(), rocur_state.vec_stage.begin(),
                      rocur_state.vec_stage.end());
      }
      if (vec_ro.size() != vec_cells.size() || rocur_state.st_fallbacks != 0 ||
          vec_ro.front().u4_row != ccell_first.u4_row ||
          vec_ro.front().u4_col != ccell_first.u4_col ||
          vec_ro.back().u4_row != ccell_last.u4_row ||
          vec_ro.back().u4_col != ccell_last.u4_col ||
          (ccell_first.b_text &&
           (std::string{vec_ro.front().str_text} !=
                fn_expect_text(ccell_first) ||
            std::string{vec_ro.back().str_text} !=
                fn_expect_text(ccell_last))) ||
          (!ccell_first.b_text &&
           (vec_ro.front().fp8_value != ccell_first.fp8_value ||
            vec_ro.back().fp8_value != ccell_last.fp8_value))) {
        std::println("{}: readonly first/last mismatch", fn_tag());
        return 1;
      }
      std::size_t st_ro_cmp{0};
      bool b_ro_same{true};
      for (const cppxls::core::RowData& row_cur : res_x->vec_rows) {
        for (const cppxls::core::Cell& cell_cur : row_cur.vec_cells) {
          if (st_ro_cmp >= vec_ro.size()) {
            b_ro_same = false;
            break;
          }
          const cppxls::xlsx::SeqCell& scell_ro{vec_ro[st_ro_cmp]};
          const std::string str_full{
              cell_cur.u4_sst != cppxls::core::kU4SstNone
                  ? wb_x.vec_sst[cell_cur.u4_sst]
                  : cell_cur.opt_str.value_or(std::string{})};
          if (scell_ro.u4_row != cell_cur.u4_row ||
              scell_ro.u4_col != cell_cur.u4_col ||
              scell_ro.e_id != cell_cur.e_id ||
              scell_ro.fp8_value != cell_cur.fp8_value ||
              scell_ro.b_bool != cell_cur.b_bool ||
              scell_ro.b_err != cell_cur.b_err ||
              scell_ro.e_errcode != cell_cur.e_errcode ||
              scell_ro.b_text !=
                  (cell_cur.e_id == cppxls::core::Record::kFormula &&
                   cell_cur.opt_str.has_value()) ||
              scell_ro.u2_xf != cell_cur.u2_xf ||
              scell_ro.str_text != str_full ||
              scell_ro.str_formula !=
                  cell_cur.opt_formula.value_or(std::string{})) {
            b_ro_same = false;
            break;
          }
          ++st_ro_cmp;
        }
        if (!b_ro_same) {
          break;
        }
      }
      if (!b_ro_same || st_ro_cmp != vec_ro.size()) {
        std::println("{}: readonly cells differ from the full pipeline",
                     fn_tag());
        return 1;
      }

      const CorpusParams params_xls{corpus_params(e_shape, e_scale, false)};
      const std::vector<cppxls::test::CorpusCell> vec_cells_xls{
          corpus_cells(e_shape, params_xls)};
      const auto res_xls{make_corpus_xls(e_shape, params_xls)};
      if (!res_xls) {
        std::println("{}: xls make failed: {}",
                     fn_tag(), res_xls.error().str_message);
        return 1;
      }
      const auto res_wb_xls{
          cppxls::xls::open_workbook_buffer(*res_xls,
                                            cppxls::core::OpenMode::kFull)};
      if (!res_wb_xls) {
        std::println("{}: xls open failed: {}",
                     fn_tag(), res_wb_xls.error().str_message);
        return 1;
      }
      const auto res_ws_xls{cppxls::xls::parse_worksheet(*res_wb_xls, 0)};
      if (!res_ws_xls) {
        std::println("{}: xls parse failed: {}",
                     fn_tag(), res_ws_xls.error().str_message);
        return 1;
      }
      std::size_t st_xls_cells{0};
      for (const cppxls::core::RowData& row_cur : res_ws_xls->vec_rows) {
        st_xls_cells += row_cur.vec_cells.size();
      }
      const cppxls::core::Cell* p_xls_first{
          sheet_cell(*res_ws_xls, vec_cells_xls.front().u4_row,
                     vec_cells_xls.front().u4_col)};
      const cppxls::core::Cell* p_xls_last{
          sheet_cell(*res_ws_xls, vec_cells_xls.back().u4_row,
                     vec_cells_xls.back().u4_col)};
      if (st_xls_cells != vec_cells.size() || p_xls_first == nullptr ||
          p_xls_last == nullptr) {
        std::println("{}: xls cells {} (want {})",
                     fn_tag(), st_xls_cells, vec_cells.size());
        return 1;
      }
      const std::string str_xls_first{
          cppxls::core::cell_text(*res_wb_xls, *p_xls_first).str_value};
      const std::string str_xls_last{
          cppxls::core::cell_text(*res_wb_xls, *p_xls_last).str_value};
      if (str_xls_first != str_x_first || str_xls_last != str_x_last) {
        std::println("{}: cross-format mismatch: [{}] vs [{}]",
                     fn_tag(), str_xls_first, str_x_first);
        return 1;
      }
      if (!fn_corpus_sst_shape(params_xls, b_rich, vec_cells.size(), vec_sst,
                               *res_xls)) {
        std::println("{}: xls sst shape wrong", fn_tag());
        return 1;
      }
    }
  }

  XlsxSpec spec_guard{};
  spec_guard.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c>"
      "<c r=\"B1\"><f t=\"shared\" ref=\"B1:B2\" si=\"0\">A1*2</f>"
      "<v>2</v></c></row></sheetData>";
  spec_guard.str_sheet2 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>";
  auto res_rbook{
      cppxls::xlsx::readonly_open_owned(make_xlsx(spec_guard), {})};
  if (!res_rbook) {
    std::println("readonly guard open failed: {}",
                 res_rbook.error().str_message);
    return 1;
  }
  cppxls::xlsx::ReadOnlyCursor rocur_guard{};
  std::size_t st_sheets{0};
  while (true) {
    const auto res_next{
        cppxls::xlsx::readonly_sheet_next(*res_rbook, rocur_guard)};
    if (!res_next) {
      std::println("readonly guard sheet failed: {}",
                   res_next.error().str_message);
      return 1;
    }
    if (!*res_next) {
      break;
    }
    ++st_sheets;
  }
  if (st_sheets != 2 || rocur_guard.st_fallbacks != 1) {
    std::println("readonly guard: {} sheets, {} fallbacks (want 2 and 1)",
                 st_sheets, rocur_guard.st_fallbacks);
    return 1;
  }
  return 0;
}

}
