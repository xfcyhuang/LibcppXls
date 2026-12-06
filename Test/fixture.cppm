export module cppxls.test.fixture;

import std;

export namespace cppxls::test {

struct ByteBuilder {
  std::vector<std::byte> vec;
};
auto fn_bb_u1(ByteBuilder& bb, std::uint8_t u1_v) -> void;
auto fn_bb_u2(ByteBuilder& bb, std::uint16_t u2_v) -> void;
auto fn_bb_u4(ByteBuilder& bb, std::uint32_t u4_v) -> void;
auto fn_bb_f8(ByteBuilder& bb, double fp8_v) -> void;
auto fn_bb_raw(ByteBuilder& bb, std::span<const std::byte> sp_v) -> void;
auto fn_bb_raw(ByteBuilder& bb, std::string_view str_v) -> void;
auto fn_bb_utf16(ByteBuilder& bb, std::u16string_view str16_v) -> void;
[[nodiscard]] auto fn_bb_take(ByteBuilder& bb) -> std::vector<std::byte>;

auto join(std::initializer_list<std::vector<std::byte>> vec_parts)
    -> std::vector<std::byte>;

auto join(std::vector<std::vector<std::byte>> vec_parts)
    -> std::vector<std::byte>;

auto rec(std::uint16_t u2_id, std::vector<std::byte> vec_body)
    -> std::vector<std::byte>;
auto bof_globals() -> std::vector<std::byte>;
auto bof_sheet() -> std::vector<std::byte>;
auto eof_rec() -> std::vector<std::byte>;
auto pad_rec(std::size_t st_len) -> std::vector<std::byte>;
auto boundsheet(std::uint32_t u4_pos) -> std::vector<std::byte>;

struct OleSpec {
  std::vector<std::byte> vec_name{};
  std::uint32_t u4_start{2};
  std::uint64_t u8_size{0};
  bool b_size_from_stream{true};
  std::vector<std::byte> vec_extra_name{};
};
auto utf16le_bytes(std::u16string_view str16_v) -> std::vector<std::byte>;

auto make_ole(std::span<const std::byte> sp_stream, const OleSpec& spec)
    -> std::vector<std::byte>;
auto default_spec() -> OleSpec;

struct ZipSpec {
  std::string str_name;
  std::string str_data;
  std::uint32_t u4_crc_override{0};
  bool b_deflate{false};
};
auto zip_crc32(std::string_view str_data) -> std::uint32_t;
auto deflate_raw(std::string_view str_data) -> std::vector<std::byte>;

auto make_zip(const std::vector<ZipSpec>& vec_entries)
    -> std::vector<std::byte>;

struct XlsxSpec {
  std::string str_sheet1{
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>1</v></c></row></sheetData>"};
  std::string str_sheet2{};
  std::string str_sst{};
  std::string str_styles{};
  std::string str_state1{};
  std::string str_state2{};
  std::string str_target1{"worksheets/sheet1.xml"};
  std::optional<std::uint32_t> opt_active{};
  bool b_1904{false};
  bool b_deflate{false};
};
auto make_xlsx(const XlsxSpec& spec) -> std::vector<std::byte>;

auto make_ole2(std::string_view str_name1, std::span<const std::byte> sp_data1,
               std::string_view str_name2, std::span<const std::byte> sp_data2)
    -> std::vector<std::byte>;

}
