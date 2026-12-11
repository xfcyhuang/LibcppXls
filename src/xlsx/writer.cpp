module;
#include <zlib.h>

module cppxls.xlsx;

import std;
import cppxls.core;

namespace cppxls::xlsx {

namespace {

constexpr std::string_view kStrXmlHead{
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"};
constexpr std::string_view kStrNsMain{
    "http://schemas.openxmlformats.org/spreadsheetml/2006/main"};
constexpr std::string_view kStrNsRel{
    "http://schemas.openxmlformats.org/officeDocument/2006/relationships"};
constexpr std::string_view kStrNsPkg{
    "http://schemas.openxmlformats.org/package/2006/relationships"};
constexpr std::string_view kStrRelWorksheet{
    "http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
    "worksheet"};
constexpr std::string_view kStrRelStyles{
    "http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
    "styles"};
constexpr std::string_view kStrRelOffice{
    "http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
    "officeDocument"};
constexpr std::uint32_t kU4RowMax{1048576};
constexpr std::uint32_t kU4ColMax{16384};
constexpr std::size_t kStNameMax{31};
constexpr std::size_t kStTextMax{32767};
constexpr std::size_t kStSheetsMax{65000};
constexpr std::uint16_t kU2DosTime{0};
constexpr std::uint16_t kU2DosDate{0x2821};
constexpr std::uint64_t kU8ZipFieldMax{0xFFFFFFFF};

[[nodiscard]] auto fn_utf8_chars(std::string_view str_source) -> std::size_t {
  std::size_t st_chars{0};
  for (const char ch_in : str_source) {
    if ((static_cast<std::byte>(ch_in) & std::byte{0xC0}) != std::byte{0x80}) {
      ++st_chars;
    }
  }
  return st_chars;
}

[[nodiscard]] auto fn_text_bad(std::string_view str_source) -> bool {
  if (!core::utf8_valid(str_source)) {
    return true;
  }
  std::size_t st_i{0};
  while (st_i < str_source.size()) {
    const auto opt_cp{core::utf8_next(str_source, st_i)};
    if (!opt_cp || !core::xml_char_ok(*opt_cp)) {
      return true;
    }
  }
  return false;
}

[[nodiscard]] auto fn_name_bad(std::string_view str_name) -> bool {
  if (str_name.empty() || fn_utf8_chars(str_name) > kStNameMax ||
      str_name.front() == '\'' || str_name.back() == '\'' ||
      fn_text_bad(str_name)) {
    return true;
  }
  for (const char ch_in : str_name) {
    if (ch_in == ':' || ch_in == '\\' || ch_in == '/' || ch_in == '?' ||
        ch_in == '*' || ch_in == '[' || ch_in == ']' ||
        static_cast<unsigned char>(ch_in) < 0x20) {
      return true;
    }
  }
  return false;
}

auto fn_escape_push(std::string& str_out, std::string_view str_in) -> void {
  for (const char ch_in : str_in) {
    switch (ch_in) {
    case '&':
      str_out += "&amp;";
      break;
    case '<':
      str_out += "&lt;";
      break;
    case '>':
      str_out += "&gt;";
      break;
    case '"':
      str_out += "&quot;";
      break;
    case '\'':
      str_out += "&apos;";
      break;
    case '\r':
      str_out += "&#13;";
      break;
    default:
      str_out += ch_in;
      break;
    }
  }
}

template <typename T>
auto fn_value_push(std::string& str_out, T v) -> void {
  std::array<char, 40> arr_buf{};
  const auto res_num{
      std::to_chars(arr_buf.data(), std::to_address(arr_buf.end()), v)};
  str_out.append(arr_buf.data(),
                 static_cast<std::size_t>(res_num.ptr - arr_buf.data()));
}

auto fn_col_push(std::string& str_out, std::uint32_t u4_col) -> void {
  std::array<char, 8> arr_digits{};
  std::size_t st_len{0};
  std::uint32_t u4_rest{u4_col + 1};
  while (u4_rest > 0) {
    u4_rest -= 1;
    arr_digits[st_len] = static_cast<char>('A' + u4_rest % 26);
    ++st_len;
    u4_rest /= 26;
  }
  while (st_len > 0) {
    --st_len;
    str_out += arr_digits[st_len];
  }
}

[[nodiscard]] auto fn_validate(const WriteWorkbook& wwb_source)
    -> core::Result<void> {
  if (wwb_source.vec_sheets.empty()) {
    return core::fail(core::ErrorCode::kInvalid, "empty workbook");
  }
  if (wwb_source.vec_sheets.size() > kStSheetsMax) {
    return core::fail(core::ErrorCode::kInvalid, "too many sheets");
  }
  std::vector<std::string> vec_lower{};
  vec_lower.reserve(wwb_source.vec_sheets.size());
  for (const WriteSheet& sheet_source : wwb_source.vec_sheets) {
    if (fn_name_bad(sheet_source.str_name)) {
      return core::fail(core::ErrorCode::kInvalid, "bad sheet name");
    }
    if (static_cast<std::uint8_t>(sheet_source.e_visibility) >
        static_cast<std::uint8_t>(core::SheetVisibility::kVeryHidden)) {
      return core::fail(core::ErrorCode::kInvalid, "bad sheet visibility");
    }
    std::string str_lower{sheet_source.str_name};
    for (char& ch_in : str_lower) {
      ch_in =
          static_cast<char>(std::tolower(static_cast<unsigned char>(ch_in)));
    }
    for (const std::string& str_prev : vec_lower) {
      if (str_prev == str_lower) {
        return core::fail(core::ErrorCode::kInvalid, "duplicate sheet name");
      }
    }
    vec_lower.push_back(std::move(str_lower));
    for (const WriteCell& wcell_source : sheet_source.vec_cells) {
      if (wcell_source.u4_row >= kU4RowMax) {
        return core::fail(core::ErrorCode::kInvalid, "row out of range");
      }
      if (wcell_source.u4_col >= kU4ColMax) {
        return core::fail(core::ErrorCode::kInvalid, "col out of range");
      }
      switch (wcell_source.e_kind) {
      case WriteKind::kNumber:
      case WriteKind::kBool:
        if (!std::isfinite(wcell_source.fp8_value)) {
          return core::fail(core::ErrorCode::kInvalid, "non-finite number");
        }
        break;
      case WriteKind::kText:
        if (fn_text_bad(wcell_source.str_text)) {
          return core::fail(core::ErrorCode::kInvalid, "bad text encoding");
        }
        if (fn_utf8_chars(wcell_source.str_text) > kStTextMax) {
          return core::fail(core::ErrorCode::kInvalid, "text too long");
        }
        break;
      case WriteKind::kError:
        if (fn_err_text(wcell_source.e_errcode) == nullptr) {
          return core::fail(core::ErrorCode::kInvalid, "bad error code");
        }
        break;
      }
    }
  }
  return {};
}

[[nodiscard]] auto fn_part_content_types(std::size_t st_sheets)
    -> std::string {
  std::string str_out{kStrXmlHead};
  str_out +=
      "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/"
      "content-types\">"
      "<Default Extension=\"rels\" ContentType=\"application/"
      "vnd.openxmlformats-package.relationships+xml\"/>"
      "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
      "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/"
      "vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>";
  for (std::size_t st_i{0}; st_i < st_sheets; ++st_i) {
    str_out +=
        "<Override PartName=\"/xl/worksheets/sheet";
    fn_value_push(str_out, static_cast<std::uint32_t>(st_i + 1));
    str_out +=
        ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument."
        "spreadsheetml.worksheet+xml\"/>";
  }
  str_out +=
      "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/"
      "vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/></Types>";
  return str_out;
}

[[nodiscard]] auto fn_part_root_rels() -> std::string {
  std::string str_out{kStrXmlHead};
  str_out += "<Relationships xmlns=\"";
  str_out += kStrNsPkg;
  str_out += "\"><Relationship Id=\"rId1\" Type=\"";
  str_out += kStrRelOffice;
  str_out += "\" Target=\"xl/workbook.xml\"/></Relationships>";
  return str_out;
}

[[nodiscard]] auto fn_part_workbook(const WriteWorkbook& wwb_source)
    -> std::string {
  std::string str_out{kStrXmlHead};
  str_out += "<workbook xmlns=\"";
  str_out += kStrNsMain;
  str_out += "\" xmlns:r=\"";
  str_out += kStrNsRel;
  str_out += "\">";
  if (wwb_source.b_1904) {
    str_out += "<workbookPr date1904=\"1\"/>";
  }
  str_out += "<bookViews><workbookView activeTab=\"0\"/></bookViews><sheets>";
  for (std::size_t st_i{0}; st_i < wwb_source.vec_sheets.size(); ++st_i) {
    const WriteSheet& sheet_source{wwb_source.vec_sheets[st_i]};
    str_out += "<sheet name=\"";
    fn_escape_push(str_out, sheet_source.str_name);
    str_out += "\" sheetId=\"";
    fn_value_push(str_out, static_cast<std::uint32_t>(st_i + 1));
    str_out += "\" r:id=\"rId";
    fn_value_push(str_out, static_cast<std::uint32_t>(st_i + 1));
    str_out += "\"";
    if (sheet_source.e_visibility == core::SheetVisibility::kHidden) {
      str_out += " state=\"hidden\"";
    } else if (sheet_source.e_visibility ==
               core::SheetVisibility::kVeryHidden) {
      str_out += " state=\"veryHidden\"";
    }
    str_out += "/>";
  }
  str_out += "</sheets></workbook>";
  return str_out;
}

[[nodiscard]] auto fn_part_wb_rels(std::size_t st_sheets) -> std::string {
  std::string str_out{kStrXmlHead};
  str_out += "<Relationships xmlns=\"";
  str_out += kStrNsPkg;
  str_out += "\">";
  for (std::size_t st_i{0}; st_i < st_sheets; ++st_i) {
    str_out += "<Relationship Id=\"rId";
    fn_value_push(str_out, static_cast<std::uint32_t>(st_i + 1));
    str_out += "\" Type=\"";
    str_out += kStrRelWorksheet;
    str_out += "\" Target=\"worksheets/sheet";
    fn_value_push(str_out, static_cast<std::uint32_t>(st_i + 1));
    str_out += ".xml\"/>";
  }
  str_out += "<Relationship Id=\"rId";
  fn_value_push(str_out, static_cast<std::uint32_t>(st_sheets + 1));
  str_out += "\" Type=\"";
  str_out += kStrRelStyles;
  str_out += "\" Target=\"styles.xml\"/></Relationships>";
  return str_out;
}

[[nodiscard]] auto fn_part_styles() -> std::string {
  std::string str_out{kStrXmlHead};
  str_out += "<styleSheet xmlns=\"";
  str_out += kStrNsMain;
  str_out +=
      "\"><fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/>"
      "</font></fonts>"
      "<fills count=\"1\"><fill><patternFill patternType=\"none\"/></fill>"
      "</fills>"
      "<borders count=\"1\"><border/></borders>"
      "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" "
      "borderId=\"0\"/></cellStyleXfs>"
      "<cellXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" "
      "borderId=\"0\" xfId=\"0\"/></cellXfs>"
      "</styleSheet>";
  return str_out;
}

[[nodiscard]] auto fn_part_sheet(const WriteSheet& sheet_source)
    -> core::Result<std::string> {
  std::vector<const WriteCell*> vec_sorted{};
  vec_sorted.reserve(sheet_source.vec_cells.size());
  for (const WriteCell& wcell_source : sheet_source.vec_cells) {
    vec_sorted.push_back(&wcell_source);
  }
  std::stable_sort(vec_sorted.begin(), vec_sorted.end(),
                   [](const WriteCell* p_a, const WriteCell* p_b) {
                     return p_a->u4_row != p_b->u4_row
                                ? p_a->u4_row < p_b->u4_row
                                : p_a->u4_col < p_b->u4_col;
                   });
  for (std::size_t st_i{1}; st_i < vec_sorted.size(); ++st_i) {
    if (vec_sorted[st_i]->u4_row == vec_sorted[st_i - 1]->u4_row &&
        vec_sorted[st_i]->u4_col == vec_sorted[st_i - 1]->u4_col) {
      return core::fail(core::ErrorCode::kInvalid, "duplicate cell coords");
    }
  }
  std::string str_out{kStrXmlHead};
  str_out += "<worksheet xmlns=\"";
  str_out += kStrNsMain;
  str_out += "\"><sheetData>";
  bool b_row_open{false};
  std::uint32_t u4_row_cur{0};
  for (const WriteCell* p_cell : vec_sorted) {
    if (!b_row_open || p_cell->u4_row != u4_row_cur) {
      if (b_row_open) {
        str_out += "</row>";
      }
      u4_row_cur = p_cell->u4_row;
      str_out += "<row r=\"";
      fn_value_push(str_out, u4_row_cur + 1);
      str_out += "\">";
      b_row_open = true;
    }
    str_out += "<c r=\"";
    fn_col_push(str_out, p_cell->u4_col);
    fn_value_push(str_out, u4_row_cur + 1);
    switch (p_cell->e_kind) {
    case WriteKind::kNumber:
      str_out += "\"><v>";
      fn_value_push(str_out, p_cell->fp8_value);
      str_out += "</v></c>";
      break;
    case WriteKind::kBool:
      str_out += "\" t=\"b\"><v>";
      str_out += p_cell->fp8_value != 0.0 ? '1' : '0';
      str_out += "</v></c>";
      break;
    case WriteKind::kError:
      str_out += "\" t=\"e\"><v>";
      str_out += fn_err_text(p_cell->e_errcode);
      str_out += "</v></c>";
      break;
    case WriteKind::kText:
      str_out += "\" t=\"inlineStr\"><is><t xml:space=\"preserve\">";
      fn_escape_push(str_out, p_cell->str_text);
      str_out += "</t></is></c>";
      break;
    }
  }
  if (b_row_open) {
    str_out += "</row>";
  }
  str_out += "</sheetData></worksheet>";
  return str_out;
}

struct ZipMeta {
  std::size_t st_off{0};
  ZipMethod e_method{ZipMethod::kStore};
  std::uint32_t u4_crc{0};
  std::uint32_t u4_comp{0};
  std::uint32_t u4_uncomp{0};
};

[[nodiscard]] auto fn_crc(std::string_view str_data) -> std::uint32_t {
  return static_cast<std::uint32_t>(
      crc32(0, reinterpret_cast<const Bytef*>(str_data.data()),
            static_cast<uInt>(str_data.size())));
}

[[nodiscard]] auto fn_deflate(std::string_view str_src,
                              std::vector<std::byte>& vec_out) -> bool {
  if (str_src.empty()) {
    return false;
  }
  const uLongf u8_bound{compressBound(static_cast<uLong>(str_src.size()))};
  std::vector<std::byte> vec_buf{u8_bound};
  z_stream stm_deflate{};
  if (deflateInit2(&stm_deflate, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8,
                   Z_DEFAULT_STRATEGY) != Z_OK) {
    return false;
  }
  stm_deflate.next_in =
      reinterpret_cast<Bytef*>(const_cast<char*>(str_src.data()));
  stm_deflate.avail_in = static_cast<uInt>(str_src.size());
  stm_deflate.next_out = reinterpret_cast<Bytef*>(vec_buf.data());
  stm_deflate.avail_out = static_cast<uInt>(u8_bound);
  const int i4_ret{deflate(&stm_deflate, Z_FINISH)};
  const uLong u8_out{stm_deflate.total_out};
  deflateEnd(&stm_deflate);
  if (i4_ret != Z_STREAM_END || u8_out >= str_src.size()) {
    return false;
  }
  vec_out.assign(vec_buf.begin(),
                 vec_buf.begin() + static_cast<std::ptrdiff_t>(u8_out));
  return true;
}

[[nodiscard]] auto fn_zip_fail(std::string_view str_msg)
    -> core::Result<std::vector<std::byte>> {
  return core::fail(core::ErrorCode::kInvalid, str_msg);
}

}

namespace detail {

auto zip_pack(std::vector<ZipItem> vec_items, std::uint64_t u8_field_max)
    -> core::Result<std::vector<std::byte>> {
  std::vector<ZipMeta> vec_meta{};
  vec_meta.reserve(vec_items.size());
  core::OutBytes ob_out{};
  for (const ZipItem& item_source : vec_items) {
    if (item_source.str_data.size() > u8_field_max) {
      return fn_zip_fail("zip entry too large");
    }
    if (ob_out.vec_bytes.size() > u8_field_max) {
      return fn_zip_fail("zip entry offset too large");
    }
    std::vector<std::byte> vec_deflated{};
    const bool b_deflated{fn_deflate(item_source.str_data, vec_deflated)};
    std::span<const std::byte> sp_payload{
        std::as_bytes(std::span{item_source.str_data})};
    if (b_deflated) {
      sp_payload = vec_deflated;
    }
    vec_meta.push_back(
        ZipMeta{ob_out.vec_bytes.size(),
                b_deflated ? ZipMethod::kDeflate : ZipMethod::kStore,
                fn_crc(item_source.str_data),
                static_cast<std::uint32_t>(sp_payload.size()),
                static_cast<std::uint32_t>(item_source.str_data.size())});
    core::u4_put(ob_out, 0x04034B50);
    core::u2_put(ob_out, 20);
    core::u2_put(ob_out, 0);
    core::u2_put(ob_out, static_cast<std::uint16_t>(vec_meta.back().e_method));
    core::u2_put(ob_out, kU2DosTime);
    core::u2_put(ob_out, kU2DosDate);
    core::u4_put(ob_out, vec_meta.back().u4_crc);
    core::u4_put(ob_out, vec_meta.back().u4_comp);
    core::u4_put(ob_out, vec_meta.back().u4_uncomp);
    core::u2_put(ob_out,
                 static_cast<std::uint16_t>(item_source.str_name.size()));
    core::u2_put(ob_out, 0);
    core::raw_put(ob_out, item_source.str_name);
    core::bytes_put(ob_out, sp_payload);
  }
  const std::size_t st_central_off{ob_out.vec_bytes.size()};
  if (st_central_off > u8_field_max) {
    return fn_zip_fail("zip directory too large");
  }
  for (std::size_t st_i{0}; st_i < vec_items.size(); ++st_i) {
    const ZipItem& item_source{vec_items[st_i]};
    const ZipMeta& meta_source{vec_meta[st_i]};
    core::u4_put(ob_out, 0x02014B50);
    core::u2_put(ob_out, 20);
    core::u2_put(ob_out, 20);
    core::u2_put(ob_out, 0);
    core::u2_put(ob_out, static_cast<std::uint16_t>(meta_source.e_method));
    core::u2_put(ob_out, kU2DosTime);
    core::u2_put(ob_out, kU2DosDate);
    core::u4_put(ob_out, meta_source.u4_crc);
    core::u4_put(ob_out, meta_source.u4_comp);
    core::u4_put(ob_out, meta_source.u4_uncomp);
    core::u2_put(ob_out,
                 static_cast<std::uint16_t>(item_source.str_name.size()));
    core::u2_put(ob_out, 0);
    core::u2_put(ob_out, 0);
    core::u2_put(ob_out, 0);
    core::u2_put(ob_out, 0);
    core::u4_put(ob_out, 0);
    core::u4_put(ob_out, static_cast<std::uint32_t>(meta_source.st_off));
    core::raw_put(ob_out, item_source.str_name);
  }
  const std::size_t st_central_size{ob_out.vec_bytes.size() - st_central_off};
  if (st_central_size > u8_field_max) {
    return fn_zip_fail("zip directory too large");
  }
  core::u4_put(ob_out, 0x06054B50);
  core::u2_put(ob_out, 0);
  core::u2_put(ob_out, 0);
  core::u2_put(ob_out, static_cast<std::uint16_t>(vec_items.size()));
  core::u2_put(ob_out, static_cast<std::uint16_t>(vec_items.size()));
  core::u4_put(ob_out, static_cast<std::uint32_t>(st_central_size));
  core::u4_put(ob_out, static_cast<std::uint32_t>(st_central_off));
  core::u2_put(ob_out, 0);
  return std::move(ob_out.vec_bytes);
}

}

auto write_workbook_bytes(const WriteWorkbook& wwb_source)
    -> core::Result<std::vector<std::byte>> {
  if (const auto res_v{fn_validate(wwb_source)}; !res_v) {
    return std::unexpected{res_v.error()};
  }
  std::vector<detail::ZipItem> vec_parts{};
  vec_parts.reserve(wwb_source.vec_sheets.size() + 5);
  vec_parts.push_back(
      detail::ZipItem{"[Content_Types].xml",
                      fn_part_content_types(wwb_source.vec_sheets.size())});
  vec_parts.push_back(detail::ZipItem{"_rels/.rels", fn_part_root_rels()});
  vec_parts.push_back(
      detail::ZipItem{"xl/workbook.xml", fn_part_workbook(wwb_source)});
  vec_parts.push_back(
      detail::ZipItem{"xl/_rels/workbook.xml.rels",
                      fn_part_wb_rels(wwb_source.vec_sheets.size())});
  vec_parts.push_back(detail::ZipItem{"xl/styles.xml", fn_part_styles()});
  for (std::size_t st_i{0}; st_i < wwb_source.vec_sheets.size(); ++st_i) {
    auto res_sheet{fn_part_sheet(wwb_source.vec_sheets[st_i])};
    if (!res_sheet) {
      return std::unexpected{res_sheet.error()};
    }
    std::string str_name{"xl/worksheets/sheet"};
    fn_value_push(str_name, static_cast<std::uint32_t>(st_i + 1));
    str_name += ".xml";
    vec_parts.push_back(detail::ZipItem{std::move(str_name),
                                        std::move(*res_sheet)});
  }
  return detail::zip_pack(std::move(vec_parts), kU8ZipFieldMax);
}

auto write_workbook_file(const std::filesystem::path& pth_file,
                         const WriteWorkbook& wwb_source)
    -> core::Result<void> {
  const auto res_bytes{write_workbook_bytes(wwb_source)};
  if (!res_bytes) {
    return std::unexpected{res_bytes.error()};
  }
  return core::write_file_bytes(pth_file, *res_bytes);
}

}
