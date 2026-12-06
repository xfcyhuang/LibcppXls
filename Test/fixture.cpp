module;

#include <zlib.h>

module cppxls.test.fixture;

import std;

namespace cppxls::test {

auto fn_bb_u1(ByteBuilder& bb, std::uint8_t u1_v) -> void {
  bb.vec.push_back(static_cast<std::byte>(u1_v));
}

auto fn_bb_u2(ByteBuilder& bb, std::uint16_t u2_v) -> void {
  fn_bb_u1(bb, static_cast<std::uint8_t>(u2_v));
  fn_bb_u1(bb, static_cast<std::uint8_t>(u2_v >> 8));
}

auto fn_bb_u4(ByteBuilder& bb, std::uint32_t u4_v) -> void {
  fn_bb_u2(bb, static_cast<std::uint16_t>(u4_v));
  fn_bb_u2(bb, static_cast<std::uint16_t>(u4_v >> 16));
}

auto fn_bb_f8(ByteBuilder& bb, double fp8_v) -> void {
  const std::uint64_t ku8_bits{std::bit_cast<std::uint64_t>(fp8_v)};
  fn_bb_u4(bb, static_cast<std::uint32_t>(ku8_bits));
  fn_bb_u4(bb, static_cast<std::uint32_t>(ku8_bits >> 32));
}

auto fn_bb_raw(ByteBuilder& bb, std::span<const std::byte> sp_v) -> void {
  bb.vec.insert(bb.vec.end(), sp_v.begin(), sp_v.end());
}

auto fn_bb_raw(ByteBuilder& bb, std::string_view str_v) -> void {
  for (const char ch : str_v) {
    bb.vec.push_back(static_cast<std::byte>(ch));
  }
}

auto fn_bb_utf16(ByteBuilder& bb, std::u16string_view str16_v) -> void {
  for (const char16_t ch : str16_v) {
    fn_bb_u2(bb, static_cast<std::uint16_t>(ch));
  }
}

[[nodiscard]] auto fn_bb_take(ByteBuilder& bb) -> std::vector<std::byte> {
  return std::move(bb.vec);
}

auto join(std::initializer_list<std::vector<std::byte>> vec_parts)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_out;
  for (const std::vector<std::byte>& vec_p : vec_parts) {
    vec_out.insert(vec_out.end(), vec_p.begin(), vec_p.end());
  }
  return vec_out;
}

auto join(std::vector<std::vector<std::byte>> vec_parts)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_out;
  for (const std::vector<std::byte>& vec_p : vec_parts) {
    vec_out.insert(vec_out.end(), vec_p.begin(), vec_p.end());
  }
  return vec_out;
}

auto rec(std::uint16_t u2_id, std::vector<std::byte> vec_body)
    -> std::vector<std::byte> {
  ByteBuilder bb;
  fn_bb_u2(bb, u2_id);
  fn_bb_u2(bb, static_cast<std::uint16_t>(vec_body.size()));
  std::vector<std::byte> vec_out{fn_bb_take(bb)};
  vec_out.insert(vec_out.end(), vec_body.begin(), vec_body.end());
  return vec_out;
}

auto bof_globals() -> std::vector<std::byte> {
  ByteBuilder bb;
  fn_bb_u2(bb, 0x0600);
  fn_bb_u2(bb, 0x0005);
  return rec(0x0809, fn_bb_take(bb));
}

auto bof_sheet() -> std::vector<std::byte> {
  ByteBuilder bb;
  fn_bb_u2(bb, 0x0600);
  fn_bb_u2(bb, 0x0010);
  return rec(0x0809, fn_bb_take(bb));
}
auto eof_rec() -> std::vector<std::byte> { return rec(0x000A, {}); }

auto pad_rec(std::size_t st_len) -> std::vector<std::byte> {
  ByteBuilder pad;
  for (std::size_t st_i{0}; st_i < st_len; ++st_i) {
    fn_bb_u1(pad, 0);
  }
  return rec(0x0001, fn_bb_take(pad));
}

auto boundsheet(std::uint32_t u4_pos) -> std::vector<std::byte> {
  ByteBuilder bb;
  fn_bb_u4(bb, u4_pos);
  fn_bb_u1(bb, 0);
  fn_bb_u1(bb, 0);
  fn_bb_u1(bb, 1);
  fn_bb_u1(bb, 0);
  fn_bb_raw(bb, "S");
  return rec(0x0085, fn_bb_take(bb));
}

auto utf16le_bytes(std::u16string_view str16_v) -> std::vector<std::byte> {
  ByteBuilder bb;
  fn_bb_utf16(bb, str16_v);
  fn_bb_u2(bb, 0);
  return fn_bb_take(bb);
}

auto make_ole(std::span<const std::byte> sp_stream, const OleSpec& spec)
    -> std::vector<std::byte> {
  constexpr std::size_t kStSector{512};
  constexpr std::size_t kStMini{64};
  constexpr std::uint32_t ku4End{0xFFFFFFFE};
  constexpr std::uint32_t ku4Free{0xFFFFFFFF};
  constexpr std::uint32_t ku4Fat{0xFFFFFFFD};
  constexpr std::uint64_t ku8Cutoff{4096};
  const bool b_mini{sp_stream.size() < ku8Cutoff};
  const std::size_t kst_mini{
      b_mini ? (sp_stream.size() + kStMini - 1) / kStMini : 0};
  const std::size_t kst_mini_bytes{kst_mini * kStMini};
  const std::size_t kst_data{
      b_mini ? (kst_mini_bytes + kStSector - 1) / kStSector
             : (sp_stream.size() + kStSector - 1) / kStSector};
  const std::uint32_t ku4_minifat_start{b_mini ? 2U : ku4End};
  const std::uint32_t ku4_root_start{b_mini ? 3U : ku4End};
  const std::uint64_t ku8_root_size{b_mini ? kst_mini_bytes : 0};
  const std::uint32_t ku4_data_start{b_mini ? 3U : 2U};

  ByteBuilder fat;
  fn_bb_u4(fat, ku4Fat);
  fn_bb_u4(fat, ku4End);
  if (b_mini) {
    fn_bb_u4(fat, ku4End);
  }
  for (std::size_t st_i{0}; st_i < kst_data; ++st_i) {
    fn_bb_u4(fat, st_i + 1 < kst_data
                  ? ku4_data_start + static_cast<std::uint32_t>(st_i) + 1
                  : ku4End);
  }
  while (fat.vec.size() < kStSector) {
    fn_bb_u4(fat, ku4Free);
  }
  std::vector<std::byte> vec_fat{fn_bb_take(fat)};

  ByteBuilder dir;
  auto push_entry = [&dir](std::span<const std::byte> sp_name,
                           std::uint8_t u1_type, std::uint32_t u4_child,
                           std::uint32_t u4_start, std::uint64_t u8_size) {
    const std::size_t kst_base{dir.vec.size()};
    dir.vec.resize(kst_base + 128);
    for (std::size_t st_i{0}; st_i < sp_name.size() && st_i < 62; ++st_i) {
      dir.vec[kst_base + st_i] = sp_name[st_i];
    }
    ByteBuilder meta;
    fn_bb_u2(meta, static_cast<std::uint16_t>(sp_name.size()));
    fn_bb_u1(meta, u1_type);
    fn_bb_u1(meta, 1);
    fn_bb_u4(meta, 0xFFFFFFFF);
    fn_bb_u4(meta, 0xFFFFFFFF);
    fn_bb_u4(meta, u4_child);
    for (std::size_t st_i{0}; st_i < 4; ++st_i) {
      fn_bb_u4(meta, 0);
    }
    for (std::size_t st_i{0}; st_i < 5; ++st_i) {
      fn_bb_u4(meta, 0);
    }
    fn_bb_u4(meta, u4_start);
    fn_bb_u4(meta, static_cast<std::uint32_t>(u8_size));
    fn_bb_u4(meta, static_cast<std::uint32_t>(u8_size >> 32));
    std::copy(meta.vec.begin(), meta.vec.end(),
              dir.vec.begin() + kst_base + 64);
  };
  push_entry(utf16le_bytes(u"Root Entry"), 5, 1, ku4_root_start,
             ku8_root_size);
  push_entry(spec.vec_name, 2, ku4Free, b_mini ? 0U : spec.u4_start,
             spec.b_size_from_stream ? sp_stream.size() : spec.u8_size);
  if (!spec.vec_extra_name.empty()) {
    push_entry(spec.vec_extra_name, 2, 0xFFFFFFFF, 0xFFFFFFFE, 0);
  }
  while (dir.vec.size() < kStSector) {
    fn_bb_u4(dir, 0);
  }
  std::vector<std::byte> vec_dir{fn_bb_take(dir)};

  ByteBuilder head;
  const std::array<std::uint8_t, 8> karr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                             0xA1, 0xB1, 0x1A, 0xE1};
  for (const std::uint8_t u1_b : karr_sig) {
    fn_bb_u1(head, u1_b);
  }
  head.vec.resize(28);
  fn_bb_u1(head, 0xFE);
  fn_bb_u1(head, 0xFF);
  fn_bb_u2(head, 9);
  fn_bb_u2(head, 6);
  head.vec.resize(44);
  fn_bb_u4(head, 1);
  fn_bb_u4(head, 1);
  head.vec.resize(60);
  fn_bb_u4(head, ku4_minifat_start);
  head.vec.resize(68);
  fn_bb_u4(head, ku4End);
  fn_bb_u4(head, 0);
  head.vec.resize(76);
  fn_bb_u4(head, 0);
  head.vec.resize(512);
  std::vector<std::byte> vec_head{fn_bb_take(head)};

  std::vector<std::byte> vec_out{std::move(vec_head)};
  vec_out.insert(vec_out.end(), vec_fat.begin(), vec_fat.end());
  vec_out.insert(vec_out.end(), vec_dir.begin(), vec_dir.end());
  if (b_mini) {
    ByteBuilder minifat;
    for (std::size_t st_i{0}; st_i < kst_mini; ++st_i) {
      fn_bb_u4(minifat, st_i + 1 < kst_mini
                        ? static_cast<std::uint32_t>(st_i + 1)
                        : ku4End);
    }
    while (minifat.vec.size() < kStSector) {
      fn_bb_u4(minifat, ku4Free);
    }
    std::vector<std::byte> vec_minifat{fn_bb_take(minifat)};
    vec_out.insert(vec_out.end(), vec_minifat.begin(), vec_minifat.end());
  }
  vec_out.insert(vec_out.end(), sp_stream.begin(), sp_stream.end());
  vec_out.resize(vec_out.size() + (kst_data * kStSector - sp_stream.size()));
  return vec_out;
}

auto default_spec() -> OleSpec {
  OleSpec spec;
  spec.vec_name = utf16le_bytes(u"Workbook");
  return spec;
}

auto zip_crc32(std::string_view str_data) -> std::uint32_t {
  std::uint32_t u4_crc{0xFFFFFFFFu};
  for (const char ch : str_data) {
    u4_crc ^= static_cast<std::uint8_t>(ch);
    for (int i_bit{0}; i_bit < 8; ++i_bit) {
      u4_crc = (u4_crc >> 1) ^ (0xEDB88320u & (0u - (u4_crc & 1u)));
    }
  }
  return u4_crc ^ 0xFFFFFFFFu;
}

auto deflate_raw(std::string_view str_data) -> std::vector<std::byte> {
  z_stream stm{};
  if (deflateInit2(&stm, 6, Z_DEFLATED, -MAX_WBITS, 8,
                   Z_DEFAULT_STRATEGY) != Z_OK) {
    return {};
  }
  std::vector<std::byte> vec_out{std::vector<std::byte>(str_data.size() + 1)};
  stm.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(str_data.data()));
  stm.avail_in = static_cast<uInt>(str_data.size());
  stm.next_out = reinterpret_cast<Bytef*>(vec_out.data());
  stm.avail_out = static_cast<uInt>(vec_out.size());
  const int i_res{deflate(&stm, Z_FINISH)};
  const std::size_t kst_got{vec_out.size() - stm.avail_out};
  const bool b_ok{i_res == Z_STREAM_END && stm.avail_in == 0};
  deflateEnd(&stm);
  if (!b_ok || kst_got >= str_data.size()) {
    return {};
  }
  vec_out.resize(kst_got);
  return vec_out;
}

auto make_zip(const std::vector<ZipSpec>& vec_entries)
    -> std::vector<std::byte> {
  ByteBuilder out;
  std::vector<std::uint32_t> vec_offsets;
  std::vector<std::uint32_t> vec_crcs;
  std::vector<std::uint32_t> vec_sizes_comp;
  std::vector<std::vector<std::byte>> vec_payloads;
  for (const ZipSpec& spec : vec_entries) {
    const std::uint32_t ku4_crc{spec.u4_crc_override != 0
                                    ? spec.u4_crc_override
                                    : zip_crc32(spec.str_data)};
    vec_offsets.push_back(static_cast<std::uint32_t>(out.vec.size()));
    vec_crcs.push_back(ku4_crc);
    vec_payloads.push_back(spec.b_deflate ? deflate_raw(spec.str_data)
                                          : std::vector<std::byte>{});
    const bool b_use_deflate{spec.b_deflate && !vec_payloads.back().empty()};
    vec_sizes_comp.push_back(
        b_use_deflate
            ? static_cast<std::uint32_t>(vec_payloads.back().size())
            : static_cast<std::uint32_t>(spec.str_data.size()));
    fn_bb_u4(out, 0x04034B50);
    fn_bb_u2(out, 20);
    fn_bb_u2(out, 0);
    fn_bb_u2(out, b_use_deflate ? 8 : 0);
    fn_bb_u2(out, 0);
    fn_bb_u2(out, 0);
    fn_bb_u4(out, ku4_crc);
    fn_bb_u4(out, vec_sizes_comp.back());
    fn_bb_u4(out, static_cast<std::uint32_t>(spec.str_data.size()));
    fn_bb_u2(out, static_cast<std::uint16_t>(spec.str_name.size()));
    fn_bb_u2(out, 0);
    for (const char ch : spec.str_name) {
      fn_bb_u1(out, static_cast<std::uint8_t>(ch));
    }
    if (b_use_deflate) {
      fn_bb_raw(out, vec_payloads.back());
    } else {
      for (const char ch : spec.str_data) {
        fn_bb_u1(out, static_cast<std::uint8_t>(ch));
      }
    }
  }
  const std::uint32_t ku4_cd_start{static_cast<std::uint32_t>(out.vec.size())};
  for (std::size_t st_i{0}; st_i < vec_entries.size(); ++st_i) {
    const ZipSpec& spec{vec_entries[st_i]};
    const bool b_use_deflate{spec.b_deflate && !vec_payloads[st_i].empty()};
    fn_bb_u4(out, 0x02014B50);
    fn_bb_u2(out, 20);
    fn_bb_u2(out, 20);
    fn_bb_u2(out, 0);
    fn_bb_u2(out, b_use_deflate ? 8 : 0);
    fn_bb_u2(out, 0);
    fn_bb_u2(out, 0);
    fn_bb_u4(out, vec_crcs[st_i]);
    fn_bb_u4(out, vec_sizes_comp[st_i]);
    fn_bb_u4(out, static_cast<std::uint32_t>(spec.str_data.size()));
    fn_bb_u2(out, static_cast<std::uint16_t>(spec.str_name.size()));
    fn_bb_u2(out, 0);
    fn_bb_u2(out, 0);
    fn_bb_u2(out, 0);
    fn_bb_u2(out, 0);
    fn_bb_u4(out, 0);
    fn_bb_u4(out, vec_offsets[st_i]);
    for (const char ch : spec.str_name) {
      fn_bb_u1(out, static_cast<std::uint8_t>(ch));
    }
  }
  const std::uint32_t ku4_cd_size{static_cast<std::uint32_t>(out.vec.size()) -
                                  ku4_cd_start};
  fn_bb_u4(out, 0x06054B50);
  fn_bb_u2(out, 0);
  fn_bb_u2(out, 0);
  fn_bb_u2(out, static_cast<std::uint16_t>(vec_entries.size()));
  fn_bb_u2(out, static_cast<std::uint16_t>(vec_entries.size()));
  fn_bb_u4(out, ku4_cd_size);
  fn_bb_u4(out, ku4_cd_start);
  fn_bb_u2(out, 0);
  return fn_bb_take(out);
}

auto make_xlsx(const XlsxSpec& spec) -> std::vector<std::byte> {
  const std::string str_xml_decl{
      "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"};
  const std::string str_ns_main{
      "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\""};
  const std::string str_ns_r{
      "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/"
      "relationships\""};
  const std::string str_rel_worksheet{
      "http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
      "worksheet"};
  std::string str_types{
      str_xml_decl +
      "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/"
      "content-types\">"
      "<Default Extension=\"rels\" ContentType=\"application/"
      "vnd.openxmlformats-package.relationships+xml\"/>"
      "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
      "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/"
      "vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
      "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType="
      "\"application/vnd.openxmlformats-officedocument.spreadsheetml."
      "worksheet+xml\"/>"};
  std::string str_sheets{"<sheet name=\"Sheet1\" sheetId=\"1\""};
  if (!spec.str_state1.empty()) {
    str_sheets += " state=\"" + spec.str_state1 + "\"";
  }
  str_sheets += " r:id=\"rId1\"/>";
  if (!spec.str_sheet2.empty()) {
    str_types +=
        "<Override PartName=\"/xl/worksheets/sheet2.xml\" ContentType="
        "\"application/vnd.openxmlformats-officedocument.spreadsheetml."
        "worksheet+xml\"/>";
    str_sheets += "<sheet name=\"Sheet2\" sheetId=\"2\"";
    if (!spec.str_state2.empty()) {
      str_sheets += " state=\"" + spec.str_state2 + "\"";
    }
    str_sheets += " r:id=\"rId2\"/>";
  }
  if (!spec.str_sst.empty()) {
    str_types +=
        "<Override PartName=\"/xl/sharedStrings.xml\" ContentType="
        "\"application/vnd.openxmlformats-officedocument.spreadsheetml."
        "sharedStrings+xml\"/>";
  }
  if (!spec.str_styles.empty()) {
    str_types +=
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/"
        "vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>";
  }
  str_types += "</Types>";
  std::string str_workbook{str_xml_decl + "<workbook " + str_ns_main + " " +
                           str_ns_r + ">"};
  if (spec.b_1904) {
    str_workbook += "<workbookPr date1904=\"1\"/>";
  }
  if (spec.opt_active) {
    std::array<char, 16> arr_active{};
    const auto res_fmt{std::to_chars(arr_active.data(),
                                     std::to_address(arr_active.end()),
                                     *spec.opt_active)};
    str_workbook += "<bookViews><workbookView activeTab=\"" +
                    std::string{arr_active.data(), res_fmt.ptr} +
                    "\"/></bookViews>";
  }
  str_workbook += "<sheets>" + str_sheets + "</sheets></workbook>";
  std::string str_rels{
      str_xml_decl +
      "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/"
      "relationships\">"
      "<Relationship Id=\"rId1\" Type=\"" +
      str_rel_worksheet + "\" Target=\"" + spec.str_target1 + "\"/>"};
  if (!spec.str_sheet2.empty()) {
    str_rels += "<Relationship Id=\"rId2\" Type=\"" + str_rel_worksheet +
                "\" Target=\"worksheets/sheet2.xml\"/>";
  }
  if (!spec.str_sst.empty()) {
    str_rels +=
        "<Relationship Id=\"rId10\" Type=\"http://schemas.openxmlformats.org/"
        "officeDocument/2006/relationships/sharedStrings\" Target="
        "\"sharedStrings.xml\"/>";
  }
  if (!spec.str_styles.empty()) {
    str_rels +=
        "<Relationship Id=\"rId11\" Type=\"http://schemas.openxmlformats.org/"
        "officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>";
  }
  str_rels += "</Relationships>";
  std::vector<ZipSpec> vec_zip;
  vec_zip.push_back({"[Content_Types].xml", str_types, 0, spec.b_deflate});
  vec_zip.push_back({"_rels/.rels",
                     str_xml_decl +
                         "<Relationships xmlns=\"http://schemas."
                         "openxmlformats.org/package/2006/relationships\">"
                         "<Relationship Id=\"rId1\" Type=\"http://schemas."
                         "openxmlformats.org/officeDocument/2006/"
                         "relationships/officeDocument\" Target=\"xl/"
                         "workbook.xml\"/></Relationships>",
                     0, spec.b_deflate});
  vec_zip.push_back({"xl/workbook.xml", str_workbook, 0, spec.b_deflate});
  vec_zip.push_back({"xl/_rels/workbook.xml.rels", str_rels, 0,
                     spec.b_deflate});
  vec_zip.push_back({"xl/worksheets/sheet1.xml",
                     str_xml_decl + "<worksheet " + str_ns_main + ">" +
                         spec.str_sheet1 + "</worksheet>",
                     0, spec.b_deflate});
  if (!spec.str_sheet2.empty()) {
    vec_zip.push_back({"xl/worksheets/sheet2.xml",
                       str_xml_decl + "<worksheet " + str_ns_main + ">" +
                           spec.str_sheet2 + "</worksheet>",
                       0, spec.b_deflate});
  }
  if (!spec.str_sst.empty()) {
    vec_zip.push_back({"xl/sharedStrings.xml",
                       str_xml_decl + "<sst " + str_ns_main + ">" +
                           spec.str_sst + "</sst>",
                       0, spec.b_deflate});
  }
  if (!spec.str_styles.empty()) {
    vec_zip.push_back({"xl/styles.xml",
                       str_xml_decl + "<styleSheet " + str_ns_main + ">" +
                           spec.str_styles + "</styleSheet>",
                       0, spec.b_deflate});
  }
  return make_zip(vec_zip);
}

auto make_ole2(std::string_view str_name1, std::span<const std::byte> sp_data1,
               std::string_view str_name2, std::span<const std::byte> sp_data2)
    -> std::vector<std::byte> {
  constexpr std::size_t kStSector{512};
  constexpr std::uint32_t ku4End{0xFFFFFFFE};
  constexpr std::uint32_t ku4Free{0xFFFFFFFF};
  constexpr std::uint32_t ku4Fat{0xFFFFFFFD};

  const std::size_t kst_a{(sp_data1.size() + kStSector - 1) / kStSector};
  const std::size_t kst_b{(sp_data2.size() + kStSector - 1) / kStSector};
  const std::uint32_t ku4_a_start{2};
  const std::uint32_t ku4_b_start{
      static_cast<std::uint32_t>(2 + kst_a)};

  ByteBuilder fat;
  fn_bb_u4(fat, ku4Fat);
  fn_bb_u4(fat, ku4End);
  for (std::size_t st_i{0}; st_i < kst_a; ++st_i) {
    fn_bb_u4(fat, st_i + 1 < kst_a
                  ? ku4_a_start + static_cast<std::uint32_t>(st_i) + 1
                  : ku4End);
  }
  for (std::size_t st_i{0}; st_i < kst_b; ++st_i) {
    fn_bb_u4(fat, st_i + 1 < kst_b
                  ? ku4_b_start + static_cast<std::uint32_t>(st_i) + 1
                  : ku4End);
  }
  while (fat.vec.size() < kStSector) {
    fn_bb_u4(fat, ku4Free);
  }
  const std::vector<std::byte> vec_fat{fn_bb_take(fat)};

  auto fn_ascii16 = [](std::string_view str_in) {
    std::u16string str16_out;
    for (const char ch : str_in) {
      str16_out.push_back(static_cast<char16_t>(ch));
    }
    return utf16le_bytes(str16_out);
  };

  ByteBuilder dir;
  auto push_entry = [&dir](std::span<const std::byte> sp_name,
                           std::uint8_t u1_type, std::uint32_t u4_right,
                           std::uint32_t u4_start, std::uint64_t u8_size) {
    const std::size_t kst_base{dir.vec.size()};
    dir.vec.resize(kst_base + 128);
    for (std::size_t st_i{0}; st_i < sp_name.size() && st_i < 62; ++st_i) {
      dir.vec[kst_base + st_i] = sp_name[st_i];
    }
    ByteBuilder meta;
    fn_bb_u2(meta, static_cast<std::uint16_t>(sp_name.size()));
    fn_bb_u1(meta, u1_type);
    fn_bb_u1(meta, 1);
    fn_bb_u4(meta, 0xFFFFFFFF);
    fn_bb_u4(meta, u4_right);
    fn_bb_u4(meta, 0xFFFFFFFF);
    for (std::size_t st_i{0}; st_i < 4; ++st_i) {
      fn_bb_u4(meta, 0);
    }
    for (std::size_t st_i{0}; st_i < 5; ++st_i) {
      fn_bb_u4(meta, 0);
    }
    fn_bb_u4(meta, u4_start);
    fn_bb_u4(meta, static_cast<std::uint32_t>(u8_size));
    fn_bb_u4(meta, static_cast<std::uint32_t>(u8_size >> 32));
    std::copy(meta.vec.begin(), meta.vec.end(),
              dir.vec.begin() + kst_base + 64);
  };
  push_entry(utf16le_bytes(u"Root Entry"), 5, 0xFFFFFFFF, ku4End, 0);
  push_entry(fn_ascii16(str_name1), 2, 2, ku4_a_start, sp_data1.size());
  push_entry(fn_ascii16(str_name2), 2, 0xFFFFFFFF, ku4_b_start,
             sp_data2.size());
  while (dir.vec.size() < kStSector) {
    fn_bb_u4(dir, 0);
  }
  const std::vector<std::byte> vec_dir{fn_bb_take(dir)};

  ByteBuilder head;
  const std::array<std::uint8_t, 8> karr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                             0xA1, 0xB1, 0x1A, 0xE1};
  for (const std::uint8_t u1_b : karr_sig) {
    fn_bb_u1(head, u1_b);
  }
  head.vec.resize(28);
  fn_bb_u1(head, 0xFE);
  fn_bb_u1(head, 0xFF);
  fn_bb_u2(head, 9);
  fn_bb_u2(head, 6);
  head.vec.resize(44);
  fn_bb_u4(head, 1);
  fn_bb_u4(head, 1);
  head.vec.resize(60);
  fn_bb_u4(head, ku4End);
  head.vec.resize(68);
  fn_bb_u4(head, ku4End);
  fn_bb_u4(head, 0);
  head.vec.resize(76);
  fn_bb_u4(head, 0);
  head.vec.resize(512);
  const std::vector<std::byte> vec_head{fn_bb_take(head)};

  ByteBuilder out;
  fn_bb_raw(out, vec_head);
  fn_bb_raw(out, vec_fat);
  fn_bb_raw(out, vec_dir);
  auto fn_pad = [&](std::span<const std::byte> sp_tail,
                    std::size_t st_len) {
    std::vector<std::byte> vec_sec{
        sp_tail.begin(),
        sp_tail.begin() +
            static_cast<std::ptrdiff_t>(std::min(sp_tail.size(), st_len))};
    vec_sec.resize(st_len, std::byte{0});
    fn_bb_raw(out, vec_sec);
  };
  for (std::size_t st_i{0}; st_i < kst_a; ++st_i) {
    fn_pad(sp_data1.subspan(st_i * kStSector), kStSector);
  }
  for (std::size_t st_i{0}; st_i < kst_b; ++st_i) {
    fn_pad(sp_data2.subspan(st_i * kStSector), kStSector);
  }
  return fn_bb_take(out);
}

}
