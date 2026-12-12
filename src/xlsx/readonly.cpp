module cppxls.xlsx;

import std;
import cppxls.core;

namespace cppxls::xlsx {

namespace {

constexpr std::size_t kStRoBytesPerCell{23};
constexpr std::size_t kStRoStageReserveCap{1000000};

auto fn_ro_text_put(ReadOnlyBook& rbook_state, std::string_view str_v)
    -> std::string_view {
  rbook_state.vec_texts.emplace_back(str_v);
  return rbook_state.vec_texts.back();
}

[[nodiscard]] auto fn_ro_tail_clean(core::XmlCursor& cur_scan) -> bool {
  while (true) {
    const auto res_kind{core::xml_next(cur_scan)};
    if (!res_kind) {
      return false;
    }
    if (*res_kind == core::XmlKind::kEnd) {
      return true;
    }
    if (*res_kind != core::XmlKind::kElem) {
      continue;
    }
    const std::string_view str_name{core::xml_local_name(cur_scan)};
    if (!core::xml_empty(cur_scan) &&
        (str_name == "mergeCells" || str_name == "sheetData")) {
      return false;
    }
    if (const auto res_skip{fn_skip_subtree(cur_scan)}; !res_skip) {
      return false;
    }
  }
}

[[nodiscard]] auto fn_ro_direct(ReadOnlyBook& rbook_state,
                                ReadOnlyCursor& rocur_state) -> bool {
  SeqStream& stream_state{rbook_state.stream_pkg};
  std::vector<SeqCell>& vec_stage{rocur_state.vec_stage};
  if (!stream_state.opt_cur) {
    return false;
  }
  vec_stage.reserve(std::min(stream_state.opt_cur->vec_data.size() /
                                 kStRoBytesPerCell,
                             kStRoStageReserveCap));
  std::uint32_t u4_prev_row{0};
  std::uint32_t u4_prev_col{0};
  bool b_first{true};
  while (true) {
    auto res_cell{seq_cell_next(stream_state)};
    if (!res_cell) {
      return false;
    }
    if (!*res_cell) {
      break;
    }
    if (stream_state.b_needs_full_path) {
      return false;
    }
    SeqCell& scell_add{vec_stage.emplace_back(**res_cell)};
    if (scell_add.e_id != core::Record::kLabelSst &&
        !scell_add.str_text.empty()) {
      scell_add.str_text = fn_ro_text_put(rbook_state, scell_add.str_text);
    }
    if (!scell_add.str_formula.empty()) {
      scell_add.str_formula =
          fn_ro_text_put(rbook_state, scell_add.str_formula);
    }
    if (!b_first &&
        (scell_add.u4_row < u4_prev_row ||
         (scell_add.u4_row == u4_prev_row &&
          scell_add.u4_col <= u4_prev_col))) {
      return false;
    }
    u4_prev_row = scell_add.u4_row;
    u4_prev_col = scell_add.u4_col;
    b_first = false;
  }
  return !stream_state.b_needs_full_path &&
         fn_ro_tail_clean(*stream_state.opt_cur);
}

[[nodiscard]] auto fn_ro_fallback(ReadOnlyBook& rbook_state,
                                  std::size_t st_idx,
                                  std::vector<SeqCell>& vec_stage)
    -> core::Result<void> {
  if (!rbook_state.opt_wb_full) {
    auto res_wb{load_xlsx(
        std::vector<std::byte>{rbook_state.stream_pkg.opt_zf->vec_data},
        core::OpenMode::kFull)};
    if (!res_wb) {
      return std::unexpected{res_wb.error()};
    }
    rbook_state.vec_ws_fallback.resize(res_wb->vec_sheets.size());
    rbook_state.opt_wb_full = std::move(*res_wb);
  }
  std::optional<core::Worksheet>& opt_ws{
      rbook_state.vec_ws_fallback[st_idx]};
  if (!opt_ws) {
    auto res_ws{parse_xlsx_worksheet(*rbook_state.opt_wb_full, st_idx)};
    if (!res_ws) {
      return std::unexpected{res_ws.error()};
    }
    opt_ws = std::move(*res_ws);
  }
  for (const core::RowData& row_cur : opt_ws->vec_rows) {
    for (const core::Cell& cell_cur : row_cur.vec_cells) {
      SeqCell scell_out{};
      scell_out.u4_row = cell_cur.u4_row;
      scell_out.u4_col = cell_cur.u4_col;
      scell_out.e_id = cell_cur.e_id;
      scell_out.fp8_value = cell_cur.fp8_value;
      scell_out.e_errcode = cell_cur.e_errcode;
      scell_out.u2_xf = cell_cur.u2_xf;
      scell_out.b_bool = cell_cur.b_bool;
      scell_out.b_err = cell_cur.b_err;
      if (cell_cur.u4_sst != core::kU4SstNone) {
        scell_out.str_text =
            rbook_state.opt_wb_full->vec_sst[cell_cur.u4_sst];
      } else if (cell_cur.opt_str) {
        scell_out.str_text = *cell_cur.opt_str;
        scell_out.b_text = cell_cur.e_id == core::Record::kFormula;
      }
      if (cell_cur.opt_formula) {
        scell_out.str_formula = *cell_cur.opt_formula;
      }
      vec_stage.push_back(scell_out);
    }
  }
  return {};
}

[[nodiscard]] auto fn_ro_book(core::Result<SeqStream> res_seq)
    -> core::Result<ReadOnlyBook> {
  if (!res_seq) {
    return std::unexpected{res_seq.error()};
  }
  if (res_seq->vec_worksheet.empty()) {
    return core::fail(core::ErrorCode::kParse, "xlsx: no sheets");
  }
  ReadOnlyBook rbook_out{};
  rbook_out.stream_pkg = std::move(*res_seq);
  return rbook_out;
}

}

auto readonly_open_file(const std::filesystem::path& pth_file,
                        std::string_view str_password)
    -> core::Result<ReadOnlyBook> {
  return fn_ro_book(seq_open_file(pth_file, str_password));
}

auto readonly_open_buffer(std::span<const std::byte> sp_data,
                          std::string_view str_password)
    -> core::Result<ReadOnlyBook> {
  return fn_ro_book(seq_open_buffer(sp_data, str_password));
}

auto readonly_open_owned(std::vector<std::byte> vec_data,
                         std::string_view str_password)
    -> core::Result<ReadOnlyBook> {
  return fn_ro_book(seq_open_owned(std::move(vec_data), str_password));
}

auto readonly_sheet_next(ReadOnlyBook& rbook_state,
                         ReadOnlyCursor& rocur_state)
    -> core::Result<bool> {
  rocur_state.vec_stage.clear();
  if (rocur_state.st_next >=
      rbook_state.stream_pkg.vec_sheet_parts.size()) {
    return false;
  }
  const std::size_t st_idx{rocur_state.st_next};
  rbook_state.stream_pkg.st_sheet = st_idx;
  const auto res_sheet{seq_sheet_next(rbook_state.stream_pkg)};
  if (!rbook_state.stream_pkg.vec_worksheet[st_idx] || !res_sheet ||
      !fn_ro_direct(rbook_state, rocur_state)) {
    rocur_state.vec_stage.clear();
    if (const auto res_fallback{
            fn_ro_fallback(rbook_state, st_idx, rocur_state.vec_stage)};
        !res_fallback) {
      return std::unexpected{res_fallback.error()};
    }
    ++rocur_state.st_fallbacks;
  }
  rocur_state.st_next = st_idx + 1;
  rocur_state.st_sheet = st_idx;
  rocur_state.str_sheet_name =
      rbook_state.stream_pkg.vec_sheet_names[st_idx];
  return true;
}

}
