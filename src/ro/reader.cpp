import std;

#include "core/error.hpp"
#include "core/fs.hpp"
#include "core/text.hpp"
#include "ro/reader.hpp"
#include "xls/reader.hpp"
#include "xlsx/reader.hpp"
#include "xlsx/seq.hpp"

namespace cppxls::ro {

namespace {

constexpr std::uint64_t ku8_grid_cell_cap{1ULL << 24};

[[nodiscard]] auto fn_is_ole(std::span<const std::byte> sp_data) -> bool {
  static constexpr std::array<std::byte, 8> karr_sig{
      std::byte{0xD0}, std::byte{0xCF}, std::byte{0x11}, std::byte{0xE0},
      std::byte{0xA1}, std::byte{0xB1}, std::byte{0x1A}, std::byte{0xE1}};
  return sp_data.size() >= karr_sig.size() &&
         std::equal(karr_sig.begin(), karr_sig.end(), sp_data.begin());
}

[[nodiscard]] auto fn_num_kind(std::uint16_t u2_id,
                               const std::vector<xls::FormatInfo>& vec_formats)
    -> NumKind {
  const auto it_find{std::ranges::find_if(
      vec_formats, [u2_id](const xls::FormatInfo& fmt) {
        return fmt.u2_index == u2_id;
      })};
  if (it_find != vec_formats.end()) {
    if (is_duration_format(it_find->str_value)) {
      return NumKind::eDuration;
    }
    if (is_date_format(it_find->str_value)) {
      return NumKind::eDate;
    }
    return NumKind::eNumber;
  }
  if (u2_id < 164 && builtin_date_format(u2_id)) {
    return NumKind::eDate;
  }
  return NumKind::eNumber;
}

[[nodiscard]] auto fn_num_info(std::uint16_t u2_xf,
                               const std::vector<xls::FormatInfo>& vec_formats,
                               const std::vector<xls::XfInfo>& vec_xfs,
                               bool b_1904) -> NumInfo {
  NumInfo info;
  info.b_1904 = b_1904;
  if (u2_xf < vec_xfs.size()) {
    info.e_kind = fn_num_kind(vec_xfs[u2_xf].u2_format, vec_formats);
  }
  return info;
}

[[nodiscard]] auto fn_cell_value(const xls::Workbook& wb,
                                 const xls::Cell& cell) -> CellValue {
  switch (cell.e_id) {
    case xls::Record::kLabelSst:
      if (cell.u4_sst < wb.vec_sst.size()) {
        return CellValue{wb.vec_sst[cell.u4_sst]};
      }
      return CellValue{std::monostate{}};
    case xls::Record::kLabel:
    case xls::Record::kRString:
      return CellValue{cell.opt_str ? *cell.opt_str : std::string{}};
    case xls::Record::kBoolErr:
      if (cell.b_err) {
        return CellValue{err_from_code(cell.u1_errcode)};
      }
      return CellValue{cell.fp8_value != 0.0};
    case xls::Record::kFormula:
    case xls::Record::kFormulaAlt:
      if (cell.b_err) {
        return CellValue{err_from_code(cell.u1_errcode)};
      }
      if (cell.b_bool) {
        return CellValue{cell.fp8_value != 0.0};
      }
      if (cell.opt_str) {
        return CellValue{*cell.opt_str};
      }
      return number_value(
          cell.fp8_value,
          fn_num_info(cell.u2_xf, wb.vec_formats, wb.vec_xfs, wb.b_1904));
    case xls::Record::kNumber:
    case xls::Record::kRk:
      return number_value(
          cell.fp8_value,
          fn_num_info(cell.u2_xf, wb.vec_formats, wb.vec_xfs, wb.b_1904));
    default:
      return CellValue{std::monostate{}};
  }
}

[[nodiscard]] auto fn_seq_value(const xlsx::SeqStream& stream,
                                const xlsx::SeqCell& cell) -> CellValue {
  switch (cell.e_id) {
    case xls::Record::kLabelSst:
    case xls::Record::kLabel:
      return CellValue{std::string{cell.str_text}};
    case xls::Record::kBoolErr:
      if (cell.b_err) {
        return CellValue{err_from_code(cell.u1_errcode)};
      }
      return CellValue{cell.fp8_value != 0.0};
    case xls::Record::kFormula:
      if (cell.b_err) {
        return CellValue{err_from_code(cell.u1_errcode)};
      }
      if (cell.b_bool) {
        return CellValue{cell.fp8_value != 0.0};
      }
      if (cell.b_text || !cell.str_text.empty()) {
        return CellValue{std::string{cell.str_text}};
      }
      return number_value(cell.fp8_value,
                          fn_num_info(cell.u2_xf, stream.vec_formats,
                                      stream.vec_xfs, stream.b_1904));
    case xls::Record::kNumber:
    case xls::Record::kRk:
      return number_value(cell.fp8_value,
                          fn_num_info(cell.u2_xf, stream.vec_formats,
                                      stream.vec_xfs, stream.b_1904));
    default:
      return CellValue{std::monostate{}};
  }
}

[[nodiscard]] auto fn_sheet_kind(std::uint8_t u1_type) -> SheetKind {
  if ((u1_type & 0x20) != 0) {
    return SheetKind::eChart;
  }
  if ((u1_type & 0x11) != 0) {
    return SheetKind::eMacro;
  }
  if (u1_type == 0) {
    return SheetKind::eWork;
  }
  return SheetKind::eOther;
}

[[nodiscard]] auto fn_sheet_visible(std::uint8_t u1_vis) -> SheetVisible {
  switch (u1_vis) {
    case 0:
      return SheetVisible::eVisible;
    case 2:
      return SheetVisible::eVeryHidden;
    default:
      return SheetVisible::eHidden;
  }
}

[[nodiscard]] auto fn_open_owned(std::vector<std::byte> vec_data,
                                 std::string_view str_password)
    -> core::Result<xls::Workbook> {
  const std::span<const std::byte> sp_data{vec_data};
  if (xlsx::looks_like_xlsx(sp_data)) {
    return xlsx::open_xlsx_owned(std::move(vec_data),
                                 xls::OpenMode::eFastRead, str_password);
  }
  if (fn_is_ole(sp_data)) {
    return xls::open_workbook_owned(std::move(vec_data),
                                    xls::OpenMode::eFastRead, str_password);
  }
  return core::fail(core::ErrorCode::kBadFormat,
                    "unrecognized workbook bytes");
}

}

Reader::Reader(xls::Workbook wb) : wb_{std::move(wb)} {
  vec_cache_.resize(wb_.vec_sheets.size());
}

auto Reader::open_file(const std::filesystem::path& pth_file,
                       std::string_view str_password) -> core::Result<Reader> {
  auto res_data{core::read_file_bytes(pth_file)};
  if (!res_data) {
    return std::unexpected{res_data.error()};
  }
  return open_owned(std::move(*res_data), str_password);
}

auto Reader::open_buffer(std::span<const std::byte> sp_data,
                         std::string_view str_password)
    -> core::Result<Reader> {
  return open_owned(std::vector<std::byte>{sp_data.begin(), sp_data.end()},
                    str_password);
}

auto Reader::open_owned(std::vector<std::byte> vec_data,
                        std::string_view str_password)
    -> core::Result<Reader> {
  auto res_wb{fn_open_owned(std::move(vec_data), str_password)};
  if (!res_wb) {
    return std::unexpected{res_wb.error()};
  }
  return Reader{std::move(*res_wb)};
}

auto Reader::sheet_names() const -> std::vector<std::string_view> {
  std::vector<std::string_view> vec_out;
  vec_out.reserve(wb_.vec_sheets.size());
  for (const xls::SheetInfo& sheet : wb_.vec_sheets) {
    vec_out.push_back(sheet.str_name);
  }
  return vec_out;
}

auto Reader::sheets_metadata() const -> std::vector<SheetMeta> {
  std::vector<SheetMeta> vec_out;
  vec_out.reserve(wb_.vec_sheets.size());
  for (const xls::SheetInfo& sheet : wb_.vec_sheets) {
    SheetMeta meta;
    meta.str_name = sheet.str_name;
    meta.e_kind = fn_sheet_kind(sheet.u1_type);
    meta.e_visible = fn_sheet_visible(sheet.u1_visibility);
    vec_out.push_back(meta);
  }
  return vec_out;
}

auto Reader::sheet_by_name(std::string_view str_name) const
    -> core::Result<std::size_t> {
  const auto it_find{std::ranges::find_if(
      wb_.vec_sheets, [str_name](const xls::SheetInfo& sheet) {
        return sheet.str_name == str_name;
      })};
  if (it_find == wb_.vec_sheets.end()) {
    return core::fail(core::ErrorCode::kSheetNotFound, "worksheet not found");
  }
  return static_cast<std::size_t>(it_find - wb_.vec_sheets.begin());
}

auto Reader::fn_ensure(std::size_t st_idx) const
    -> core::Result<const xls::Worksheet*> {
  if (st_idx >= wb_.vec_sheets.size()) {
    return core::fail(core::ErrorCode::kSheetNotFound,
                      "worksheet index out of range");
  }
  if (!vec_cache_[st_idx].has_value()) {
    auto res_ws{xls::parse_worksheet(wb_, st_idx)};
    if (!res_ws) {
      return std::unexpected{res_ws.error()};
    }
    vec_cache_[st_idx] = std::move(*res_ws);
  }
  return &*vec_cache_[st_idx];
}

auto Reader::read(std::size_t st_idx, const ReadOpts& opts) const
    -> core::Result<SheetGrid> {
  const auto res_ws{fn_ensure(st_idx)};
  if (!res_ws) {
    return std::unexpected{res_ws.error()};
  }
  const xls::Worksheet& ws{**res_ws};
  SheetGrid grid;
  grid.vec_merges = ws.vec_merges;
  bool b_any{false};
  std::uint32_t u4_r0{0xFFFFFFFF};
  std::uint32_t u4_c0{0xFFFFFFFF};
  std::uint32_t u4_r1{0};
  std::uint32_t u4_c1{0};
  for (std::size_t st_r{0}; st_r < ws.vec_rows.size(); ++st_r) {
    const std::uint32_t ku4_row{static_cast<std::uint32_t>(st_r)};
    for (const xls::Cell& cell : ws.vec_rows[st_r].vec_cells) {
      if (cell.e_id == xls::Record::kBlank) {
        continue;
      }
      b_any = true;
      u4_r0 = std::min(u4_r0, ku4_row);
      u4_c0 = std::min(u4_c0, cell.u4_col);
      u4_r1 = std::max(u4_r1, ku4_row);
      u4_c1 = std::max(u4_c1, cell.u4_col);
    }
  }
  if (b_any) {
    if (!opts.b_skip_empty_area) {
      u4_r0 = 0;
      u4_c0 = 0;
    }
    if (opts.opt_nrows) {
      if (*opts.opt_nrows == 0) {
        b_any = false;
      } else {
        const std::uint32_t ku4_cap{
            static_cast<std::uint32_t>(*opts.opt_nrows - 1)};
        u4_r1 = std::min(u4_r1, ku4_cap);
        if (u4_r1 < u4_r0) {
          b_any = false;
        }
      }
    }
  }
  if (b_any) {
    const std::uint64_t ku8_rows{
        static_cast<std::uint64_t>(u4_r1) - u4_r0 + 1};
    const std::uint64_t ku8_cols{
        static_cast<std::uint64_t>(u4_c1) - u4_c0 + 1};
    if (ku8_rows * ku8_cols > ku8_grid_cell_cap) {
      return core::fail(core::ErrorCode::kOutOfMemory,
                        "worksheet grid too large; use iter_rows or nrows");
    }
    grid.u4_r0 = u4_r0;
    grid.u4_c0 = u4_c0;
    grid.u4_r1 = u4_r1;
    grid.u4_c1 = u4_c1;
    grid.vec_rows.assign(static_cast<std::size_t>(ku8_rows),
                         std::vector<CellValue>(static_cast<std::size_t>(
                             ku8_cols)));
    if (opts.b_formulas) {
      grid.vec_formulas.assign(
          static_cast<std::size_t>(ku8_rows),
          std::vector<std::string>(static_cast<std::size_t>(ku8_cols)));
    }
    for (std::size_t st_r{u4_r0}; st_r <= u4_r1 && st_r < ws.vec_rows.size();
         ++st_r) {
      for (const xls::Cell& cell : ws.vec_rows[st_r].vec_cells) {
        if (cell.e_id == xls::Record::kBlank || cell.u4_col < u4_c0 ||
            cell.u4_col > u4_c1) {
          continue;
        }
        const std::size_t kst_col{
            static_cast<std::size_t>(cell.u4_col - u4_c0)};
        grid.vec_rows[st_r - u4_r0][kst_col] = fn_cell_value(wb_, cell);
        if (opts.b_formulas && cell.opt_formula) {
          grid.vec_formulas[st_r - u4_r0][kst_col] = *cell.opt_formula;
        }
      }
    }
  }
  return grid;
}

auto Reader::iter_rows(std::size_t st_idx) const -> core::Result<RowIter> {
  if (st_idx >= wb_.vec_sheets.size()) {
    return core::fail(core::ErrorCode::kSheetNotFound,
                      "worksheet index out of range");
  }
  if (!wb_.b_xlsx) {
    return core::fail(core::ErrorCode::kInvalid,
                      "row iteration requires xlsx workbook");
  }
  if (wb_.sp_xlsx_zip == nullptr) {
    return core::fail(core::ErrorCode::kInvalid,
                      "row iteration requires open file source");
  }
  const std::string& str_target{wb_.vec_sheets[st_idx].str_name};
  RowIter it;
  auto res_stream{
      xlsx::seq_attach(std::static_pointer_cast<xlsx::ZipFile>(wb_.sp_xlsx_zip))};
  if (!res_stream) {
    return std::unexpected{res_stream.error()};
  }
  xlsx::SeqStream& stream{*res_stream};
  const auto it_find{
      std::ranges::find(stream.vec_sheet_names, str_target)};
  if (it_find == stream.vec_sheet_names.end()) {
    return core::fail(core::ErrorCode::kSheetNotFound,
                      "worksheet part missing");
  }
  stream.st_sheet =
      static_cast<std::size_t>(it_find - stream.vec_sheet_names.begin());
  auto res_name{xlsx::seq_sheet_next(stream)};
  if (!res_name) {
    return std::unexpected{res_name.error()};
  }
  if (!*res_name) {
    return core::fail(core::ErrorCode::kSheetNotFound,
                      "worksheet part missing");
  }
  it.opt_stream = std::move(*res_stream);
  return it;
}

auto RowIter::next()
    -> core::Result<std::optional<std::span<const CellValue>>> {
  if (b_done || !opt_stream) {
    return std::optional<std::span<const CellValue>>{};
  }
  xlsx::SeqStream& stream{*opt_stream};
  while (true) {
    if (b_active && u4_row_next < u4_row_cur) {
      u4_row_index = u4_row_next;
      u4_row_next += 1;
      return std::optional<std::span<const CellValue>>{
          std::span<const CellValue>{}};
    }
    if (b_active && b_flush) {
      u4_row_index = u4_row_cur;
      u4_row_next = u4_row_cur + 1;
      b_active = false;
      b_flush = false;
      return std::optional<std::span<const CellValue>>{
          std::span<const CellValue>{vec_row}};
    }
    std::uint32_t u4_r{0};
    std::uint32_t u4_c{0};
    CellValue val{};
    if (b_pending) {
      b_pending = false;
      u4_r = u4_pending_row;
      u4_c = u4_pending_col;
      val = std::move(val_pending);
    } else {
      const auto res_cell{xlsx::seq_cell_next(stream)};
      if (!res_cell) {
        return std::unexpected{res_cell.error()};
      }
      if (!*res_cell) {
        if (b_active && !vec_row.empty()) {
          b_flush = true;
          continue;
        }
        b_done = true;
        return std::optional<std::span<const CellValue>>{};
      }
      u4_r = (*res_cell)->u4_row;
      u4_c = (*res_cell)->u4_col;
      val = fn_seq_value(stream, **res_cell);
    }
    if (!b_active) {
      b_active = true;
      u4_row_cur = u4_r;
      vec_row.clear();
    }
    if (u4_r == u4_row_cur) {
      if (vec_row.size() <= u4_c) {
        vec_row.resize(static_cast<std::size_t>(u4_c) + 1);
      }
      vec_row[u4_c] = std::move(val);
    } else {
      b_pending = true;
      u4_pending_row = u4_r;
      u4_pending_col = u4_c;
      val_pending = std::move(val);
      b_flush = true;
    }
  }
}

}
