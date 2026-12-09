module cppxls.core;

import std;

namespace cppxls::core {

auto operator|(FontAttr e_a, FontAttr e_b) -> FontAttr {
  return static_cast<FontAttr>(static_cast<std::uint16_t>(e_a) |
                               static_cast<std::uint16_t>(e_b));
}

auto operator|=(FontAttr& e_a, FontAttr e_b) -> FontAttr& {
  e_a = e_a | e_b;
  return e_a;
}

auto operator&(FontAttr e_a, FontAttr e_b) -> FontAttr {
  return static_cast<FontAttr>(static_cast<std::uint16_t>(e_a) &
                               static_cast<std::uint16_t>(e_b));
}

auto operator&=(FontAttr& e_a, FontAttr e_b) -> FontAttr& {
  e_a = e_a & e_b;
  return e_a;
}

auto operator|(ColFlags e_a, ColFlags e_b) -> ColFlags {
  return static_cast<ColFlags>(static_cast<std::uint16_t>(e_a) |
                               static_cast<std::uint16_t>(e_b));
}

auto operator|=(ColFlags& e_a, ColFlags e_b) -> ColFlags& {
  e_a = e_a | e_b;
  return e_a;
}

auto operator&(ColFlags e_a, ColFlags e_b) -> ColFlags {
  return static_cast<ColFlags>(static_cast<std::uint16_t>(e_a) &
                               static_cast<std::uint16_t>(e_b));
}

auto operator&=(ColFlags& e_a, ColFlags e_b) -> ColFlags& {
  e_a = e_a & e_b;
  return e_a;
}

auto workbook_set_attachment(Workbook& wb_target, void* p_state,
                             std::function<void(void*)> fn_release) -> void {
  wb_target.up_attachment = FormatAttachment{p_state, std::move(fn_release)};
}

auto workbook_attachment(const Workbook& wb_source) -> void* {
  return wb_source.up_attachment.get();
}

auto worksheet_row_count(const Worksheet& ws_source) -> std::size_t {
  return ws_source.vec_rows.size();
}

auto worksheet_col_count(const Worksheet& ws_source) -> std::size_t {
  if (ws_source.b_empty) {
    return 0;
  }
  return static_cast<std::size_t>(ws_source.u4_maxcol) + 1;
}

auto cell_text(const Workbook& wb_source, const Cell& cell_source) -> CellText {
  if (cell_source.e_id == Record::kLabelSst) {
    if (cell_source.u4_sst < wb_source.vec_sst.size()) {
      return CellText{wb_source.vec_sst[cell_source.u4_sst], true};
    }
    return CellText{std::string{}, true};
  }
  if (cell_source.opt_str) {
    return CellText{*cell_source.opt_str, true};
  }
  if (cell_source.b_err) {
    return CellText{"#ERR", false};
  }
  if (cell_source.b_bool) {
    return CellText{cell_source.fp8_value != 0.0 ? "true" : "false", false};
  }
  if (cell_source.e_id == Record::kLabel ||
      cell_source.e_id == Record::kBlank) {
    return CellText{std::string{}, false};
  }
  std::array<char, 48> arr_buf{};
  const auto res_fmt{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()),
                    cell_source.fp8_value)};
  if (res_fmt.ec != std::errc{}) {
    return CellText{"#FMT", false};
  }
  return CellText{std::string{arr_buf.data(),
                              static_cast<std::size_t>(res_fmt.ptr
                                                       - arr_buf.data())},
                  false};
}

auto cell_font(const Workbook& wb_source, const Cell& cell_source)
    -> const FontInfo* {
  if (cell_source.u2_xf >= wb_source.vec_xfs.size()) {
    return nullptr;
  }
  const std::uint16_t u2_font{wb_source.vec_xfs[cell_source.u2_xf].u2_font};
  if (u2_font >= wb_source.vec_fonts.size()) {
    return nullptr;
  }
  return &wb_source.vec_fonts[u2_font];
}

}
