import std;

#include "core/bytes.hpp"
#include "core/error.hpp"
#include "core/fs.hpp"
#include "core/text.hpp"
#include "writer/biff.hpp"
#include "writer/cfb.hpp"

namespace cppxls::writer {

namespace {

using core::OutBytes;

constexpr std::uint16_t ku2_max_col = 255;
constexpr std::size_t kst_merge_per_rec = 1027;
constexpr std::size_t kst_label_body_max = 8224;
constexpr std::size_t kst_label_chars_max = (kst_label_body_max - 9) / 2;
constexpr std::size_t kst_name_units_max = 31;
constexpr std::size_t kst_sheet_count_max = 255;
constexpr std::string_view kstr_name_bad = ":\\/?*[]";
constexpr std::size_t kst_xf_count = 16;
constexpr std::uint16_t ku2_default_xf = 0x000F;

constexpr std::uint16_t ku2_rec_eof = 0x000A;
constexpr std::uint16_t ku2_rec_window1 = 0x003D;
constexpr std::uint16_t ku2_rec_font = 0x0031;
constexpr std::uint16_t ku2_rec_boundsheet = 0x0085;
constexpr std::uint16_t ku2_rec_mergedcells = 0x00E5;
constexpr std::uint16_t ku2_rec_xf = 0x00E0;
constexpr std::uint16_t ku2_rec_dimensions = 0x0200;
constexpr std::uint16_t ku2_rec_row = 0x0208;
constexpr std::uint16_t ku2_rec_number = 0x0203;
constexpr std::uint16_t ku2_rec_label = 0x0204;
constexpr std::uint16_t ku2_rec_window2 = 0x023E;
constexpr std::uint16_t ku2_rec_bof = 0x0809;

auto rec(std::uint16_t u2_id, std::vector<std::byte> vec_body)
    -> std::vector<std::byte> {
  OutBytes out;
  out.u2(u2_id)
      .u2(static_cast<std::uint16_t>(vec_body.size()))
      .bytes(vec_body);
  return std::move(out.vec);
}

auto bof_rec(std::uint16_t u2_substream) -> std::vector<std::byte> {
  OutBytes body;
  body.u2(0x0600).u2(u2_substream);
  return rec(ku2_rec_bof, std::move(body.vec));
}

auto same_coords(const WriteCell* p_a, const WriteCell* p_b) -> bool {
  return p_a->u2_row == p_b->u2_row && p_a->u2_col == p_b->u2_col;
}

auto serialize_sheet(const WriteSheet& ws)
    -> core::Result<std::vector<std::byte>> {
  for (const core::MergeRange& range : ws.vec_merges) {
    if (range.u2_r2 < range.u2_r1 || range.u2_c2 < range.u2_c1) {
      return core::fail(core::ErrorCode::kInvalid,
                        "merge range inverted: " + ws.str_name);
    }
    if (range.u2_c2 > ku2_max_col) {
      return core::fail(core::ErrorCode::kInvalid,
                        "merge column out of range: " + ws.str_name);
    }
  }

  std::vector<const WriteCell*> vec_cells;
  vec_cells.reserve(ws.vec_cells.size());
  for (const WriteCell& cell : ws.vec_cells) {
    if (cell.u2_col > ku2_max_col) {
      return core::fail(core::ErrorCode::kInvalid,
                        "cell column out of range: " + ws.str_name);
    }
    vec_cells.push_back(&cell);
  }
  std::stable_sort(vec_cells.begin(), vec_cells.end(),
                   [](const WriteCell* p_a, const WriteCell* p_b) {
                     return p_a->u2_row == p_b->u2_row
                                ? p_a->u2_col < p_b->u2_col
                                : p_a->u2_row < p_b->u2_row;
                   });
  std::vector<const WriteCell*> vec_final;
  vec_final.reserve(vec_cells.size());
  for (std::size_t st_i{0}; st_i < vec_cells.size(); ++st_i) {
    if (st_i + 1 < vec_cells.size() &&
        same_coords(vec_cells[st_i], vec_cells[st_i + 1])) {
      continue;
    }
    vec_final.push_back(vec_cells[st_i]);
  }

  bool b_any{!vec_final.empty() || !ws.vec_merges.empty()};
  std::uint16_t ku2_row_first{0};
  std::uint16_t ku2_row_last{0};
  std::uint16_t ku2_col_first{0};
  std::uint16_t ku2_col_last{0};
  const auto fn_expand{[&](std::uint16_t ku2_row, std::uint16_t ku2_col) {
    if (!b_any) {
      ku2_row_first = ku2_row;
      ku2_row_last = ku2_row;
      ku2_col_first = ku2_col;
      ku2_col_last = ku2_col;
      b_any = true;
      return;
    }
    ku2_row_first = std::min(ku2_row_first, ku2_row);
    ku2_row_last = std::max(ku2_row_last, ku2_row);
    ku2_col_first = std::min(ku2_col_first, ku2_col);
    ku2_col_last = std::max(ku2_col_last, ku2_col);
  }};
  for (const WriteCell* p_cell : vec_final) {
    fn_expand(p_cell->u2_row, p_cell->u2_col);
  }
  for (const core::MergeRange& range : ws.vec_merges) {
    fn_expand(range.u2_r1, range.u2_c1);
    fn_expand(range.u2_r2, range.u2_c2);
  }

  OutBytes out;
  out.bytes(bof_rec(0x0010));

  OutBytes dims;
  dims.u4(ku2_row_first)
      .u4(b_any ? static_cast<std::uint32_t>(ku2_row_last) + 1 : 0U)
      .u2(ku2_col_first)
      .u2(b_any ? static_cast<std::uint16_t>(ku2_col_last) + 1
                : std::uint16_t{0})
      .u2(0);
  out.bytes(rec(ku2_rec_dimensions, std::move(dims.vec)));

  std::size_t st_i{0};
  while (st_i < vec_final.size()) {
    std::size_t st_row_end{st_i + 1};
    while (st_row_end < vec_final.size() &&
           vec_final[st_row_end]->u2_row == vec_final[st_i]->u2_row) {
      ++st_row_end;
    }
    OutBytes row;
    row.u2(vec_final[st_i]->u2_row)
        .u2(vec_final[st_i]->u2_col)
        .u2(static_cast<std::uint16_t>(
                vec_final[st_row_end - 1]->u2_col) +
            1)
        .u2(0x00F0)
        .u2(0)
        .u2(0)
        .u2(0)
        .u2(ku2_default_xf);
    out.bytes(rec(ku2_rec_row, std::move(row.vec)));
    for (std::size_t st_c{st_i}; st_c < st_row_end; ++st_c) {
      const WriteCell& cell{*vec_final[st_c]};
      if (cell.opt_str) {
        const std::u16string str16{core::encode_utf16(*cell.opt_str)};
        if (str16.size() > kst_label_chars_max) {
          return core::fail(core::ErrorCode::kInvalid,
                            "inline string too long: " + ws.str_name);
        }
        OutBytes label;
        label.u2(cell.u2_row)
            .u2(cell.u2_col)
            .u2(ku2_default_xf)
            .u2(static_cast<std::uint16_t>(str16.size()))
            .u1(0x01)
            .u16s(str16);
        out.bytes(rec(ku2_rec_label, std::move(label.vec)));
      } else {
        OutBytes num;
        num.u2(cell.u2_row).u2(cell.u2_col).u2(ku2_default_xf).f8(
            cell.fp8_value);
        out.bytes(rec(ku2_rec_number, std::move(num.vec)));
      }
    }
    st_i = st_row_end;
  }

  for (std::size_t st_m{0}; st_m < ws.vec_merges.size();
       st_m += kst_merge_per_rec) {
    const std::size_t kst_take{
        std::min(kst_merge_per_rec, ws.vec_merges.size() - st_m)};
    OutBytes body;
    body.u2(static_cast<std::uint16_t>(kst_take));
    for (std::size_t st_j{0}; st_j < kst_take; ++st_j) {
      const core::MergeRange& range{ws.vec_merges[st_m + st_j]};
      body.u2(range.u2_r1).u2(range.u2_r2).u2(range.u2_c1).u2(range.u2_c2);
    }
    out.bytes(rec(ku2_rec_mergedcells, std::move(body.vec)));
  }

  OutBytes win;
  win.u2(0x00B6)
      .u2(0)
      .u2(0)
      .u2(0x0040)
      .u2(0)
      .u2(0)
      .u2(0)
      .u2(0)
      .u2(0);
  out.bytes(rec(ku2_rec_window2, std::move(win.vec)));
  out.bytes(rec(ku2_rec_eof, {}));
  return std::move(out.vec);
}

auto serialize_globals(const std::vector<std::u16string>& vec_names,
                       const std::vector<std::uint32_t>& vec_positions)
    -> std::vector<std::byte> {
  OutBytes out;
  out.bytes(bof_rec(0x0005));

  OutBytes win;
  win.u2(0x0078)
      .u2(0x0078)
      .u2(0x1F40)
      .u2(0x0E4C)
      .u2(0x0038)
      .u2(0)
      .u2(0)
      .u2(1)
      .u2(0x0258);
  out.bytes(rec(ku2_rec_window1, std::move(win.vec)));

  OutBytes font;
  font.u2(200)
      .u2(0)
      .u2(0)
      .u2(0x0190)
      .u2(0)
      .u1(0)
      .u1(0)
      .u1(1)
      .u1(0)
      .u1(5)
      .u1(0x01)
      .u16s(u"Arial");
  out.bytes(rec(ku2_rec_font, std::move(font.vec)));

  for (std::size_t st_x{0}; st_x < kst_xf_count; ++st_x) {
    OutBytes xf;
    xf.u2(0).u2(0).u2(0x0001);
    xf.vec.resize(20);
    out.bytes(rec(ku2_rec_xf, std::move(xf.vec)));
  }

  for (std::size_t st_s{0}; st_s < vec_names.size(); ++st_s) {
    OutBytes bs;
    bs.u4(vec_positions[st_s])
        .u1(0)
        .u1(0)
        .u1(static_cast<std::uint8_t>(vec_names[st_s].size()))
        .u1(0x01)
        .u16s(vec_names[st_s]);
    out.bytes(rec(ku2_rec_boundsheet, std::move(bs.vec)));
  }

  out.bytes(rec(ku2_rec_eof, {}));
  return std::move(out.vec);
}

}

auto write_workbook_bytes(const WriteWorkbook& wb)
    -> core::Result<std::vector<std::byte>> {
  if (wb.vec_sheets.empty()) {
    return core::fail(core::ErrorCode::kInvalid,
                      "workbook needs at least one sheet");
  }
  if (wb.vec_sheets.size() > kst_sheet_count_max) {
    return core::fail(core::ErrorCode::kInvalid, "too many sheets");
  }
  std::vector<std::u16string> vec_names;
  vec_names.reserve(wb.vec_sheets.size());
  std::set<std::u16string> set_seen;
  for (const WriteSheet& ws : wb.vec_sheets) {
    if (ws.str_name.find_first_of(kstr_name_bad) != std::string::npos) {
      return core::fail(core::ErrorCode::kInvalid,
                        "sheet name has illegal character: " + ws.str_name);
    }
    const std::u16string str16{core::encode_utf16(ws.str_name)};
    if (str16.empty() || str16.size() > kst_name_units_max) {
      return core::fail(core::ErrorCode::kInvalid,
                        "sheet name length out of range: " + ws.str_name);
    }
    if (!set_seen.insert(str16).second) {
      return core::fail(core::ErrorCode::kInvalid,
                        "duplicate sheet name: " + ws.str_name);
    }
    vec_names.push_back(str16);
  }
  std::vector<std::vector<std::byte>> vec_sheet_bytes;
  vec_sheet_bytes.reserve(wb.vec_sheets.size());
  for (const WriteSheet& ws : wb.vec_sheets) {
    auto res_sheet{serialize_sheet(ws)};
    if (!res_sheet) {
      return std::unexpected{res_sheet.error()};
    }
    vec_sheet_bytes.push_back(std::move(*res_sheet));
  }

  std::vector<std::uint32_t> vec_positions(wb.vec_sheets.size(), 0);
  const std::vector<std::byte> vec_globals{serialize_globals(vec_names,
                                                             vec_positions)};
  std::size_t st_pos{vec_globals.size()};
  for (std::size_t st_s{0}; st_s < vec_sheet_bytes.size(); ++st_s) {
    vec_positions[st_s] = static_cast<std::uint32_t>(st_pos);
    st_pos += vec_sheet_bytes[st_s].size();
  }

  OutBytes stream;
  stream.bytes(serialize_globals(vec_names, vec_positions));
  for (std::vector<std::byte>& vec_sheet : vec_sheet_bytes) {
    stream.bytes(vec_sheet);
  }
  return build_cfb("Workbook", std::span<const std::byte>{stream.vec});
}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wb) -> core::Result<void> {
  auto res_bytes{write_workbook_bytes(wb)};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  return core::write_file_bytes(pth_file, *res_bytes);
}

}
