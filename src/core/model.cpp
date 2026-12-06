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

auto workbook_set_attachment(Workbook& wb, void* p_state,
                             std::function<void(void*)> fn_release) -> void {
  wb.up_attachment = FormatAttachment{p_state, std::move(fn_release)};
}

auto workbook_attachment(const Workbook& wb) -> void* {
  return wb.up_attachment.get();
}

auto worksheet_row_count(const Worksheet& ws) -> std::size_t {
  return ws.vec_rows.size();
}

auto worksheet_col_count(const Worksheet& ws) -> std::size_t {
  if (ws.b_empty) {
    return 0;
  }
  return static_cast<std::size_t>(ws.u4_maxcol) + 1;
}

auto cell_text(const Workbook& wb, const Cell& cell) -> CellText {
  if (cell.e_id == Record::kLabelSst) {
    if (cell.u4_sst < wb.vec_sst.size()) {
      return CellText{wb.vec_sst[cell.u4_sst], true};
    }
    return CellText{std::string{}, true};
  }
  if (cell.opt_str) {
    return CellText{*cell.opt_str, true};
  }
  if (cell.b_err) {
    return CellText{"#ERR", false};
  }
  if (cell.b_bool) {
    return CellText{cell.fp8_value != 0.0 ? "true" : "false", false};
  }
  if (cell.e_id == Record::kLabel || cell.e_id == Record::kBlank) {
    return CellText{std::string{}, false};
  }
  std::array<char, 48> arr_buf{};
  const auto res_fmt{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()),
                    cell.fp8_value)};
  if (res_fmt.ec != std::errc{}) {
    return CellText{"#FMT", false};
  }
  return CellText{std::string{arr_buf.data(),
                              static_cast<std::size_t>(res_fmt.ptr
                                                       - arr_buf.data())},
                  false};
}

auto cell_font(const Workbook& wb, const Cell& cell) -> const FontInfo* {
  if (cell.u2_xf >= wb.vec_xfs.size()) {
    return nullptr;
  }
  const std::uint16_t ku2_font{wb.vec_xfs[cell.u2_xf].u2_font};
  if (ku2_font >= wb.vec_fonts.size()) {
    return nullptr;
  }
  return &wb.vec_fonts[ku2_font];
}

}
