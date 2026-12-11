module;

#include <zlib.h>

module cppxls.test.fixture;

import std;

namespace cppxls::test {

auto fn_bb_u1(ByteBuilder& bb_target, std::uint8_t u1_v) -> void {
  bb_target.vec_bytes.push_back(static_cast<std::byte>(u1_v));
}

auto fn_bb_u2(ByteBuilder& bb_target, std::uint16_t u2_v) -> void {
  fn_bb_u1(bb_target, static_cast<std::uint8_t>(u2_v));
  fn_bb_u1(bb_target, static_cast<std::uint8_t>(u2_v >> 8));
}

auto fn_bb_u4(ByteBuilder& bb_target, std::uint32_t u4_v) -> void {
  fn_bb_u2(bb_target, static_cast<std::uint16_t>(u4_v));
  fn_bb_u2(bb_target, static_cast<std::uint16_t>(u4_v >> 16));
}

auto fn_bb_f8(ByteBuilder& bb_target, double fp8_v) -> void {
  const std::uint64_t u8_bits{std::bit_cast<std::uint64_t>(fp8_v)};
  fn_bb_u4(bb_target, static_cast<std::uint32_t>(u8_bits));
  fn_bb_u4(bb_target, static_cast<std::uint32_t>(u8_bits >> 32));
}

auto fn_bb_raw(ByteBuilder& bb_target,
               std::span<const std::byte> sp_v) -> void {
  bb_target.vec_bytes.insert(bb_target.vec_bytes.end(), sp_v.begin(),
                            sp_v.end());
}

auto fn_bb_raw(ByteBuilder& bb_target, std::string_view str_v) -> void {
  for (const char ch_in : str_v) {
    bb_target.vec_bytes.push_back(static_cast<std::byte>(ch_in));
  }
}

auto fn_bb_utf16(ByteBuilder& bb_target, std::u16string_view str16_v) -> void {
  for (const char16_t ch_in : str16_v) {
    fn_bb_u2(bb_target, static_cast<std::uint16_t>(ch_in));
  }
}

[[nodiscard]] auto fn_bb_take(ByteBuilder& bb_target)
    -> std::vector<std::byte> {
  return std::move(bb_target.vec_bytes);
}

auto join(std::initializer_list<std::vector<std::byte>> vec_parts)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_out{};
  for (const std::vector<std::byte>& vec_p : vec_parts) {
    vec_out.insert(vec_out.end(), vec_p.begin(), vec_p.end());
  }
  return vec_out;
}

auto join(std::vector<std::vector<std::byte>> vec_parts)
    -> std::vector<std::byte> {
  std::vector<std::byte> vec_out{};
  for (const std::vector<std::byte>& vec_p : vec_parts) {
    vec_out.insert(vec_out.end(), vec_p.begin(), vec_p.end());
  }
  return vec_out;
}

auto rec(std::uint16_t u2_id, std::vector<std::byte> vec_body)
    -> std::vector<std::byte> {
  ByteBuilder bb_out{};
  fn_bb_u2(bb_out, u2_id);
  fn_bb_u2(bb_out, static_cast<std::uint16_t>(vec_body.size()));
  std::vector<std::byte> vec_out{fn_bb_take(bb_out)};
  vec_out.insert(vec_out.end(), vec_body.begin(), vec_body.end());
  return vec_out;
}

auto bof_globals() -> std::vector<std::byte> {
  ByteBuilder bb_out{};
  fn_bb_u2(bb_out, kU2Biff8);
  fn_bb_u2(bb_out, kU2SubGlobals);
  return rec(kU2RecBof, fn_bb_take(bb_out));
}

auto bof_sheet() -> std::vector<std::byte> {
  ByteBuilder bb_out{};
  fn_bb_u2(bb_out, kU2Biff8);
  fn_bb_u2(bb_out, kU2SubSheet);
  return rec(kU2RecBof, fn_bb_take(bb_out));
}
auto eof_rec() -> std::vector<std::byte> {
  return rec(kU2RecEof, {});
}

auto pad_rec(std::size_t st_len) -> std::vector<std::byte> {
  ByteBuilder bb_pad{};
  for (std::size_t st_i{0}; st_i < st_len; ++st_i) {
    fn_bb_u1(bb_pad, 0);
  }
  return rec(0x0001, fn_bb_take(bb_pad));
}

auto boundsheet(std::uint32_t u4_pos) -> std::vector<std::byte> {
  ByteBuilder bb_out{};
  fn_bb_u4(bb_out, u4_pos);
  fn_bb_u1(bb_out, 0);
  fn_bb_u1(bb_out, 0);
  fn_bb_u1(bb_out, 1);
  fn_bb_u1(bb_out, 0);
  fn_bb_raw(bb_out, "S");
  return rec(kU2RecBoundsheet, fn_bb_take(bb_out));
}

auto utf16le_bytes(std::u16string_view str16_v) -> std::vector<std::byte> {
  ByteBuilder bb_out{};
  fn_bb_utf16(bb_out, str16_v);
  fn_bb_u2(bb_out, 0);
  return fn_bb_take(bb_out);
}

auto make_ole(std::span<const std::byte> sp_stream, const OleSpec& ospec_source)
    -> std::vector<std::byte> {
  const bool b_mini{sp_stream.size() < kStCutoff};
  const std::size_t st_mini{b_mini ? (sp_stream.size() + kStMini - 1) / kStMini
                                   : 0};
  const std::size_t st_mini_bytes{st_mini * kStMini};
  const std::size_t st_data{b_mini ? (st_mini_bytes + kStSector - 1) / kStSector
                                   : (sp_stream.size() + kStSector - 1) /
                                         kStSector};
  const std::uint32_t u4_minifat_start{b_mini ? 2U : kU4EndOfChain};
  const std::uint32_t u4_root_start{b_mini ? 3U : kU4EndOfChain};
  const std::uint64_t u8_root_size{b_mini ? st_mini_bytes : 0};
  const std::uint32_t u4_data_start{b_mini ? 3U : 2U};

  ByteBuilder bb_fat{};
  fn_bb_u4(bb_fat, kU4FatSect);
  fn_bb_u4(bb_fat, kU4EndOfChain);
  if (b_mini) {
    fn_bb_u4(bb_fat, kU4EndOfChain);
  }
  for (std::size_t st_i{0}; st_i < st_data; ++st_i) {
    fn_bb_u4(bb_fat, st_i + 1 < st_data
                         ? u4_data_start + static_cast<std::uint32_t>(st_i) + 1
                         : kU4EndOfChain);
  }
  while (bb_fat.vec_bytes.size() < kStSector) {
    fn_bb_u4(bb_fat, kU4FreeSect);
  }
  std::vector<std::byte> vec_fat{fn_bb_take(bb_fat)};

  ByteBuilder bb_dir{};
  auto fn_push_entry = [&bb_dir](std::span<const std::byte> sp_name,
                                 std::uint8_t u1_type, std::uint32_t u4_child,
                                 std::uint32_t u4_start,
                                 std::uint64_t u8_size) {
    const std::size_t st_base{bb_dir.vec_bytes.size()};
    bb_dir.vec_bytes.resize(st_base + 128);
    for (std::size_t st_i{0}; st_i < sp_name.size() && st_i < 62; ++st_i) {
      bb_dir.vec_bytes[st_base + st_i] = sp_name[st_i];
    }
    ByteBuilder bb_meta{};
    fn_bb_u2(bb_meta, static_cast<std::uint16_t>(sp_name.size()));
    fn_bb_u1(bb_meta, u1_type);
    fn_bb_u1(bb_meta, 1);
    fn_bb_u4(bb_meta, kU4FreeSect);
    fn_bb_u4(bb_meta, kU4FreeSect);
    fn_bb_u4(bb_meta, u4_child);
    for (std::size_t st_i{0}; st_i < 4; ++st_i) {
      fn_bb_u4(bb_meta, 0);
    }
    for (std::size_t st_i{0}; st_i < 5; ++st_i) {
      fn_bb_u4(bb_meta, 0);
    }
    fn_bb_u4(bb_meta, u4_start);
    fn_bb_u4(bb_meta, static_cast<std::uint32_t>(u8_size));
    fn_bb_u4(bb_meta, static_cast<std::uint32_t>(u8_size >> 32));
    std::copy(bb_meta.vec_bytes.begin(), bb_meta.vec_bytes.end(),
              bb_dir.vec_bytes.begin() + st_base + 64);
  };
  fn_push_entry(utf16le_bytes(u"Root Entry"), 5, 1, u4_root_start,
                u8_root_size);
  fn_push_entry(ospec_source.vec_name, 2, kU4FreeSect,
                b_mini ? 0U : ospec_source.u4_start,
                ospec_source.b_size_from_stream ? sp_stream.size()
                                                : ospec_source.u8_size);
  if (!ospec_source.vec_extra_name.empty()) {
    fn_push_entry(ospec_source.vec_extra_name, 2, kU4FreeSect, kU4EndOfChain,
                  0);
  }
  while (bb_dir.vec_bytes.size() < kStSector) {
    fn_bb_u4(bb_dir, 0);
  }
  std::vector<std::byte> vec_dir{fn_bb_take(bb_dir)};

  ByteBuilder bb_head{};
  const std::array<std::uint8_t, 8> arr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                            0xA1, 0xB1, 0x1A, 0xE1};
  for (const std::uint8_t u1_b : arr_sig) {
    fn_bb_u1(bb_head, u1_b);
  }
  bb_head.vec_bytes.resize(28);
  fn_bb_u1(bb_head, 0xFE);
  fn_bb_u1(bb_head, 0xFF);
  fn_bb_u2(bb_head, 9);
  fn_bb_u2(bb_head, 6);
  bb_head.vec_bytes.resize(44);
  fn_bb_u4(bb_head, 1);
  fn_bb_u4(bb_head, 1);
  bb_head.vec_bytes.resize(60);
  fn_bb_u4(bb_head, u4_minifat_start);
  bb_head.vec_bytes.resize(68);
  fn_bb_u4(bb_head, kU4EndOfChain);
  fn_bb_u4(bb_head, 0);
  bb_head.vec_bytes.resize(76);
  fn_bb_u4(bb_head, 0);
  bb_head.vec_bytes.resize(kStSector);
  std::vector<std::byte> vec_head{fn_bb_take(bb_head)};

  std::vector<std::byte> vec_out{std::move(vec_head)};
  vec_out.insert(vec_out.end(), vec_fat.begin(), vec_fat.end());
  vec_out.insert(vec_out.end(), vec_dir.begin(), vec_dir.end());
  if (b_mini) {
    ByteBuilder bb_minifat{};
    for (std::size_t st_i{0}; st_i < st_mini; ++st_i) {
      fn_bb_u4(bb_minifat, st_i + 1 < st_mini
                               ? static_cast<std::uint32_t>(st_i + 1)
                               : kU4EndOfChain);
    }
    while (bb_minifat.vec_bytes.size() < kStSector) {
      fn_bb_u4(bb_minifat, kU4FreeSect);
    }
    std::vector<std::byte> vec_minifat{fn_bb_take(bb_minifat)};
    vec_out.insert(vec_out.end(), vec_minifat.begin(), vec_minifat.end());
  }
  vec_out.insert(vec_out.end(), sp_stream.begin(), sp_stream.end());
  vec_out.resize(vec_out.size() + (st_data * kStSector - sp_stream.size()));
  return vec_out;
}

auto default_spec() -> OleSpec {
  OleSpec ospec_out{};
  ospec_out.vec_name = utf16le_bytes(u"Workbook");
  return ospec_out;
}

auto zip_crc32(std::string_view str_data) -> std::uint32_t {
  std::uint32_t u4_crc{0xFFFFFFFFu};
  for (const char ch_in : str_data) {
    u4_crc ^= static_cast<std::uint8_t>(ch_in);
    for (int i4_bit{0}; i4_bit < 8; ++i4_bit) {
      u4_crc = (u4_crc >> 1) ^ (0xEDB88320u & (0u - (u4_crc & 1u)));
    }
  }
  return u4_crc ^ 0xFFFFFFFFu;
}

auto deflate_raw(std::string_view str_data) -> std::vector<std::byte> {
  z_stream stm_deflate{};
  if (deflateInit2(&stm_deflate, 6, Z_DEFLATED, -MAX_WBITS, 8,
                   Z_DEFAULT_STRATEGY) != Z_OK) {
    return {};
  }
  std::vector<std::byte> vec_out{std::vector<std::byte>(str_data.size() + 1)};
  stm_deflate.next_in =
      reinterpret_cast<Bytef*>(const_cast<char*>(str_data.data()));
  stm_deflate.avail_in = static_cast<uInt>(str_data.size());
  stm_deflate.next_out = reinterpret_cast<Bytef*>(vec_out.data());
  stm_deflate.avail_out = static_cast<uInt>(vec_out.size());
  const int i4_res{deflate(&stm_deflate, Z_FINISH)};
  const std::size_t st_got{vec_out.size() - stm_deflate.avail_out};
  const bool b_ok{i4_res == Z_STREAM_END && stm_deflate.avail_in == 0};
  deflateEnd(&stm_deflate);
  if (!b_ok || st_got >= str_data.size()) {
    return {};
  }
  vec_out.resize(st_got);
  return vec_out;
}

auto make_zip(const std::vector<ZipSpec>& vec_entries)
    -> std::vector<std::byte> {
  ByteBuilder bb_out{};
  std::vector<std::uint32_t> vec_offsets{};
  std::vector<std::uint32_t> vec_crcs{};
  std::vector<std::uint32_t> vec_sizes_comp{};
  std::vector<std::vector<std::byte>> vec_payloads{};
  for (const ZipSpec& zspec_cur : vec_entries) {
    const std::uint32_t u4_crc{zspec_cur.u4_crc_override != 0
                                   ? zspec_cur.u4_crc_override
                                   : zip_crc32(zspec_cur.str_data)};
    vec_offsets.push_back(static_cast<std::uint32_t>(bb_out.vec_bytes.size()));
    vec_crcs.push_back(u4_crc);
    vec_payloads.push_back(zspec_cur.b_deflate ? deflate_raw(zspec_cur.str_data)
                                               : std::vector<std::byte>{});
    const bool b_use_deflate{zspec_cur.b_deflate &&
                             !vec_payloads.back().empty()};
    vec_sizes_comp.push_back(
        b_use_deflate
            ? static_cast<std::uint32_t>(vec_payloads.back().size())
            : static_cast<std::uint32_t>(zspec_cur.str_data.size()));
    fn_bb_u4(bb_out, 0x04034B50);
    fn_bb_u2(bb_out, 20);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, b_use_deflate ? 8 : 0);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, 0);
    fn_bb_u4(bb_out, u4_crc);
    fn_bb_u4(bb_out, vec_sizes_comp.back());
    fn_bb_u4(bb_out, static_cast<std::uint32_t>(zspec_cur.str_data.size()));
    fn_bb_u2(bb_out, static_cast<std::uint16_t>(zspec_cur.str_name.size()));
    fn_bb_u2(bb_out, 0);
    for (const char ch_in : zspec_cur.str_name) {
      fn_bb_u1(bb_out, static_cast<std::uint8_t>(ch_in));
    }
    if (b_use_deflate) {
      fn_bb_raw(bb_out, vec_payloads.back());
    } else {
      for (const char ch_in : zspec_cur.str_data) {
        fn_bb_u1(bb_out, static_cast<std::uint8_t>(ch_in));
      }
    }
  }
  const std::uint32_t u4_cd_start{
      static_cast<std::uint32_t>(bb_out.vec_bytes.size())};
  for (std::size_t st_i{0}; st_i < vec_entries.size(); ++st_i) {
    const ZipSpec& zspec_source{vec_entries[st_i]};
    const bool b_use_deflate{zspec_source.b_deflate &&
                             !vec_payloads[st_i].empty()};
    fn_bb_u4(bb_out, 0x02014B50);
    fn_bb_u2(bb_out, 20);
    fn_bb_u2(bb_out, 20);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, b_use_deflate ? 8 : 0);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, 0);
    fn_bb_u4(bb_out, vec_crcs[st_i]);
    fn_bb_u4(bb_out, vec_sizes_comp[st_i]);
    fn_bb_u4(bb_out, static_cast<std::uint32_t>(zspec_source.str_data.size()));
    fn_bb_u2(bb_out, static_cast<std::uint16_t>(zspec_source.str_name.size()));
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, 0);
    fn_bb_u2(bb_out, 0);
    fn_bb_u4(bb_out, 0);
    fn_bb_u4(bb_out, vec_offsets[st_i]);
    for (const char ch_in : zspec_source.str_name) {
      fn_bb_u1(bb_out, static_cast<std::uint8_t>(ch_in));
    }
  }
  const std::uint32_t u4_cd_size{
      static_cast<std::uint32_t>(bb_out.vec_bytes.size()) - u4_cd_start};
  fn_bb_u4(bb_out, 0x06054B50);
  fn_bb_u2(bb_out, 0);
  fn_bb_u2(bb_out, 0);
  fn_bb_u2(bb_out, static_cast<std::uint16_t>(vec_entries.size()));
  fn_bb_u2(bb_out, static_cast<std::uint16_t>(vec_entries.size()));
  fn_bb_u4(bb_out, u4_cd_size);
  fn_bb_u4(bb_out, u4_cd_start);
  fn_bb_u2(bb_out, 0);
  return fn_bb_take(bb_out);
}

auto make_xlsx(const XlsxSpec& spec_source) -> std::vector<std::byte> {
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
  if (!spec_source.str_state1.empty()) {
    str_sheets += " state=\"" + spec_source.str_state1 + "\"";
  }
  str_sheets += " r:id=\"rId1\"/>";
  if (!spec_source.str_sheet2.empty()) {
    str_types +=
        "<Override PartName=\"/xl/worksheets/sheet2.xml\" ContentType="
        "\"application/vnd.openxmlformats-officedocument.spreadsheetml."
        "worksheet+xml\"/>";
    str_sheets += "<sheet name=\"Sheet2\" sheetId=\"2\"";
    if (!spec_source.str_state2.empty()) {
      str_sheets += " state=\"" + spec_source.str_state2 + "\"";
    }
    str_sheets += " r:id=\"rId2\"/>";
  }
  if (!spec_source.str_sst.empty()) {
    str_types +=
        "<Override PartName=\"/xl/sharedStrings.xml\" ContentType="
        "\"application/vnd.openxmlformats-officedocument.spreadsheetml."
        "sharedStrings+xml\"/>";
  }
  if (!spec_source.str_styles.empty()) {
    str_types +=
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/"
        "vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>";
  }
  str_types += "</Types>";
  std::string str_workbook{str_xml_decl + "<workbook " + str_ns_main + " " +
                           str_ns_r + ">"};
  if (spec_source.b_1904) {
    str_workbook += "<workbookPr date1904=\"1\"/>";
  }
  if (spec_source.opt_active) {
    std::array<char, 16> arr_active{};
    const auto res_fmt{std::to_chars(arr_active.data(),
                                     std::to_address(arr_active.end()),
                                     *spec_source.opt_active)};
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
      str_rel_worksheet + "\" Target=\"" + spec_source.str_target1 + "\"/>"};
  if (!spec_source.str_sheet2.empty()) {
    str_rels += "<Relationship Id=\"rId2\" Type=\"" + str_rel_worksheet +
                "\" Target=\"worksheets/sheet2.xml\"/>";
  }
  if (!spec_source.str_sst.empty()) {
    str_rels +=
        "<Relationship Id=\"rId10\" Type=\"http://schemas.openxmlformats.org/"
        "officeDocument/2006/relationships/sharedStrings\" Target="
        "\"sharedStrings.xml\"/>";
  }
  if (!spec_source.str_styles.empty()) {
    str_rels +=
        "<Relationship Id=\"rId11\" Type=\"http://schemas.openxmlformats.org/"
        "officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>";
  }
  str_rels += "</Relationships>";
  std::vector<ZipSpec> vec_zip{};
  vec_zip.push_back(
      {"[Content_Types].xml", str_types, 0, spec_source.b_deflate});
  vec_zip.push_back({"_rels/.rels",
                     str_xml_decl +
                         "<Relationships xmlns=\"http://schemas."
                         "openxmlformats.org/package/2006/relationships\">"
                         "<Relationship Id=\"rId1\" Type=\"http://schemas."
                         "openxmlformats.org/officeDocument/2006/"
                         "relationships/officeDocument\" Target=\"xl/"
                         "workbook.xml\"/></Relationships>",
                     0, spec_source.b_deflate});
  vec_zip.push_back(
      {"xl/workbook.xml", str_workbook, 0, spec_source.b_deflate});
  vec_zip.push_back(
      {"xl/_rels/workbook.xml.rels", str_rels, 0, spec_source.b_deflate});
  vec_zip.push_back({"xl/worksheets/sheet1.xml",
                     str_xml_decl + "<worksheet " + str_ns_main + ">" +
                         spec_source.str_sheet1 + "</worksheet>",
                     0, spec_source.b_deflate});
  if (!spec_source.str_sheet2.empty()) {
    vec_zip.push_back({"xl/worksheets/sheet2.xml",
                       str_xml_decl + "<worksheet " + str_ns_main + ">" +
                           spec_source.str_sheet2 + "</worksheet>",
                       0, spec_source.b_deflate});
  }
  if (!spec_source.str_sst.empty()) {
    vec_zip.push_back({"xl/sharedStrings.xml",
                       str_xml_decl + "<sst " + str_ns_main + ">" +
                           spec_source.str_sst + "</sst>",
                       0, spec_source.b_deflate});
  }
  if (!spec_source.str_styles.empty()) {
    vec_zip.push_back({"xl/styles.xml",
                       str_xml_decl + "<styleSheet " + str_ns_main + ">" +
                           spec_source.str_styles + "</styleSheet>",
                       0, spec_source.b_deflate});
  }
  return make_zip(vec_zip);
}

auto make_ole2(std::string_view str_name1, std::span<const std::byte> sp_data1,
               std::string_view str_name2, std::span<const std::byte> sp_data2)
    -> std::vector<std::byte> {

  const std::size_t st_a{(sp_data1.size() + kStSector - 1) / kStSector};
  const std::size_t st_b{(sp_data2.size() + kStSector - 1) / kStSector};
  const std::uint32_t u4_a_start{2};
  const std::uint32_t u4_b_start{static_cast<std::uint32_t>(2 + st_a)};

  ByteBuilder bb_fat{};
  fn_bb_u4(bb_fat, kU4FatSect);
  fn_bb_u4(bb_fat, kU4EndOfChain);
  for (std::size_t st_i{0}; st_i < st_a; ++st_i) {
    fn_bb_u4(bb_fat, st_i + 1 < st_a
                         ? u4_a_start + static_cast<std::uint32_t>(st_i) + 1
                         : kU4EndOfChain);
  }
  for (std::size_t st_i{0}; st_i < st_b; ++st_i) {
    fn_bb_u4(bb_fat, st_i + 1 < st_b
                         ? u4_b_start + static_cast<std::uint32_t>(st_i) + 1
                         : kU4EndOfChain);
  }
  while (bb_fat.vec_bytes.size() < kStSector) {
    fn_bb_u4(bb_fat, kU4FreeSect);
  }
  const std::vector<std::byte> vec_fat{fn_bb_take(bb_fat)};

  auto fn_ascii16 = [](std::string_view str_in) {
    std::u16string str16_out{};
    for (const char ch_in : str_in) {
      str16_out.push_back(static_cast<char16_t>(ch_in));
    }
    return utf16le_bytes(str16_out);
  };

  ByteBuilder bb_dir{};
  auto fn_push_entry = [&bb_dir](std::span<const std::byte> sp_name,
                                 std::uint8_t u1_type, std::uint32_t u4_right,
                                 std::uint32_t u4_start,
                                 std::uint64_t u8_size) {
    const std::size_t st_base{bb_dir.vec_bytes.size()};
    bb_dir.vec_bytes.resize(st_base + 128);
    for (std::size_t st_i{0}; st_i < sp_name.size() && st_i < 62; ++st_i) {
      bb_dir.vec_bytes[st_base + st_i] = sp_name[st_i];
    }
    ByteBuilder bb_meta{};
    fn_bb_u2(bb_meta, static_cast<std::uint16_t>(sp_name.size()));
    fn_bb_u1(bb_meta, u1_type);
    fn_bb_u1(bb_meta, 1);
    fn_bb_u4(bb_meta, kU4FreeSect);
    fn_bb_u4(bb_meta, u4_right);
    fn_bb_u4(bb_meta, kU4FreeSect);
    for (std::size_t st_i{0}; st_i < 4; ++st_i) {
      fn_bb_u4(bb_meta, 0);
    }
    for (std::size_t st_i{0}; st_i < 5; ++st_i) {
      fn_bb_u4(bb_meta, 0);
    }
    fn_bb_u4(bb_meta, u4_start);
    fn_bb_u4(bb_meta, static_cast<std::uint32_t>(u8_size));
    fn_bb_u4(bb_meta, static_cast<std::uint32_t>(u8_size >> 32));
    std::copy(bb_meta.vec_bytes.begin(), bb_meta.vec_bytes.end(),
              bb_dir.vec_bytes.begin() + st_base + 64);
  };
  fn_push_entry(utf16le_bytes(u"Root Entry"), 5, kU4FreeSect, kU4EndOfChain, 0);
  fn_push_entry(fn_ascii16(str_name1), 2, 2, u4_a_start, sp_data1.size());
  fn_push_entry(fn_ascii16(str_name2), 2, kU4FreeSect, u4_b_start,
                sp_data2.size());
  while (bb_dir.vec_bytes.size() < kStSector) {
    fn_bb_u4(bb_dir, 0);
  }
  const std::vector<std::byte> vec_dir{fn_bb_take(bb_dir)};

  ByteBuilder bb_head{};
  const std::array<std::uint8_t, 8> arr_sig{0xD0, 0xCF, 0x11, 0xE0,
                                            0xA1, 0xB1, 0x1A, 0xE1};
  for (const std::uint8_t u1_b : arr_sig) {
    fn_bb_u1(bb_head, u1_b);
  }
  bb_head.vec_bytes.resize(28);
  fn_bb_u1(bb_head, 0xFE);
  fn_bb_u1(bb_head, 0xFF);
  fn_bb_u2(bb_head, 9);
  fn_bb_u2(bb_head, 6);
  bb_head.vec_bytes.resize(44);
  fn_bb_u4(bb_head, 1);
  fn_bb_u4(bb_head, 1);
  bb_head.vec_bytes.resize(60);
  fn_bb_u4(bb_head, kU4EndOfChain);
  bb_head.vec_bytes.resize(68);
  fn_bb_u4(bb_head, kU4EndOfChain);
  fn_bb_u4(bb_head, 0);
  bb_head.vec_bytes.resize(76);
  fn_bb_u4(bb_head, 0);
  bb_head.vec_bytes.resize(kStSector);
  const std::vector<std::byte> vec_head{fn_bb_take(bb_head)};

  ByteBuilder bb_out{};
  fn_bb_raw(bb_out, vec_head);
  fn_bb_raw(bb_out, vec_fat);
  fn_bb_raw(bb_out, vec_dir);
  auto fn_pad = [&](std::span<const std::byte> sp_tail,
                    std::size_t st_len) {
    std::vector<std::byte> vec_sec{
        sp_tail.begin(),
        sp_tail.begin() +
            static_cast<std::ptrdiff_t>(std::min(sp_tail.size(), st_len))};
    vec_sec.resize(st_len, std::byte{0});
    fn_bb_raw(bb_out, vec_sec);
  };
  for (std::size_t st_i{0}; st_i < st_a; ++st_i) {
    fn_pad(sp_data1.subspan(st_i * kStSector), kStSector);
  }
  for (std::size_t st_i{0}; st_i < st_b; ++st_i) {
    fn_pad(sp_data2.subspan(st_i * kStSector), kStSector);
  }
  return fn_bb_take(bb_out);
}

}
