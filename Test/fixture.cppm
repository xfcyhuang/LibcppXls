export module cppxls.test.fixture;

import std;
import cppxls.core;

export namespace cppxls::test {

struct ByteBuilder {
  std::vector<std::byte> vec_bytes{};
};
auto fn_bb_u1(ByteBuilder& bb_target, std::uint8_t u1_v) -> void;
auto fn_bb_u2(ByteBuilder& bb_target, std::uint16_t u2_v) -> void;
auto fn_bb_u4(ByteBuilder& bb_target, std::uint32_t u4_v) -> void;
auto fn_bb_f8(ByteBuilder& bb_target, double fp8_v) -> void;
auto fn_bb_raw(ByteBuilder& bb_target, std::span<const std::byte> sp_v) -> void;
auto fn_bb_raw(ByteBuilder& bb_target, std::string_view str_v) -> void;
auto fn_bb_utf16(ByteBuilder& bb_target, std::u16string_view str16_v) -> void;
[[nodiscard]] auto fn_bb_take(ByteBuilder& bb_target) -> std::vector<std::byte>;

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

using core::Record;

constexpr std::uint16_t kU2RecBof{static_cast<std::uint16_t>(Record::kBof)};
constexpr std::uint16_t kU2RecEof{static_cast<std::uint16_t>(Record::kEof)};
constexpr std::uint16_t kU2RecContinue{
    static_cast<std::uint16_t>(Record::kContinue)};
constexpr std::uint16_t kU2RecSst{static_cast<std::uint16_t>(Record::kSst)};
constexpr std::uint16_t kU2RecLabelSst{
    static_cast<std::uint16_t>(Record::kLabelSst)};
constexpr std::uint16_t kU2RecNumber{
    static_cast<std::uint16_t>(Record::kNumber)};
constexpr std::uint16_t kU2RecLabel{static_cast<std::uint16_t>(Record::kLabel)};
constexpr std::uint16_t kU2RecFormula{
    static_cast<std::uint16_t>(Record::kFormula)};
constexpr std::uint16_t kU2RecRow{static_cast<std::uint16_t>(Record::kRow)};
constexpr std::uint16_t kU2RecString{
    static_cast<std::uint16_t>(Record::kString)};
constexpr std::uint16_t kU2RecBoolErr{
    static_cast<std::uint16_t>(Record::kBoolErr)};
constexpr std::uint16_t kU2RecBlank{static_cast<std::uint16_t>(Record::kBlank)};
constexpr std::uint16_t kU2RecRk{static_cast<std::uint16_t>(Record::kRk)};
constexpr std::uint16_t kU2RecMulBlank{
    static_cast<std::uint16_t>(Record::kMulBlank)};
constexpr std::uint16_t kU2RecRString{
    static_cast<std::uint16_t>(Record::kRString)};
constexpr std::uint16_t kU2RecArray{static_cast<std::uint16_t>(Record::kArray)};
constexpr std::uint16_t kU2RecSharedFmla{
    static_cast<std::uint16_t>(Record::kSharedFmla)};
constexpr std::uint16_t kU2RecBoundsheet{
    static_cast<std::uint16_t>(Record::kBoundsheet)};
constexpr std::uint16_t kU2RecMergedcells{
    static_cast<std::uint16_t>(Record::kMergedCells)};
constexpr std::uint16_t kU2RecWindow1{
    static_cast<std::uint16_t>(Record::kWindow1)};
constexpr std::uint16_t kU2RecDefColWidth{
    static_cast<std::uint16_t>(Record::kDefColWidth)};
constexpr std::uint16_t kU2RecColInfo{
    static_cast<std::uint16_t>(Record::kColInfo)};
constexpr std::uint16_t kU2RecFont{static_cast<std::uint16_t>(Record::kFont)};
constexpr std::uint16_t kU2RecFontAlt{
    static_cast<std::uint16_t>(Record::kFontAlt)};
constexpr std::uint16_t kU2RecFormat{
    static_cast<std::uint16_t>(Record::kFormat)};
constexpr std::uint16_t kU2RecXf{static_cast<std::uint16_t>(Record::kXf)};
constexpr std::uint16_t kU2RecCodepage{
    static_cast<std::uint16_t>(Record::kCodepage)};
constexpr std::uint16_t kU2RecDateMode{
    static_cast<std::uint16_t>(Record::kDateMode)};
constexpr std::uint16_t kU2RecFilePass{
    static_cast<std::uint16_t>(Record::kFilePass)};
constexpr std::uint16_t kU2RecDimensions{0x0200};
constexpr std::uint16_t kU2SubGlobals{0x0005};
constexpr std::uint16_t kU2SubSheet{0x0010};
constexpr std::uint16_t kU2Biff5{0x0500};
constexpr std::uint16_t kU2Biff8{0x0600};
constexpr std::size_t kStSector{512};
constexpr std::size_t kStMini{64};
constexpr std::uint32_t kU4EndOfChain{0xFFFFFFFE};
constexpr std::uint32_t kU4FreeSect{0xFFFFFFFF};
constexpr std::uint32_t kU4FatSect{0xFFFFFFFD};
constexpr std::size_t kStCutoff{4096};
constexpr std::size_t kStRecBodyMax{8224};

struct OleSpec {
  std::vector<std::byte> vec_name{};
  std::uint32_t u4_start{2};
  std::uint64_t u8_size{0};
  bool b_size_from_stream{true};
  std::vector<std::byte> vec_extra_name{};
};
auto utf16le_bytes(std::u16string_view str16_v) -> std::vector<std::byte>;

auto make_ole(std::span<const std::byte> sp_stream, const OleSpec& ospec_source)
    -> std::vector<std::byte>;
auto default_spec() -> OleSpec;

struct ZipSpec {
  std::string str_name{};
  std::string str_data{};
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
auto make_xlsx(const XlsxSpec& spec_source) -> std::vector<std::byte>;

auto make_ole2(std::string_view str_name1, std::span<const std::byte> sp_data1,
               std::string_view str_name2, std::span<const std::byte> sp_data2)
    -> std::vector<std::byte>;

}
