export module cppxls.core;

import std;

export namespace cppxls::core {

enum class ErrorCode : std::uint8_t {
  kOk,
  kOpen,
  kRead,
  kParse,
  kOutOfMemory,
  kUnsupportedEncryption,
  kWrongPassword,
  kNullArgument,
  kStreamNotFound,
  kInvalid,
  kWrite,
  kSheetNotFound,
  kBadFormat,
};

struct Error {
  ErrorCode e_code{ErrorCode::kOk};
  std::string str_message{};
};

template <typename T>
using Result = std::expected<T, Error>;

[[nodiscard]] auto fail(ErrorCode e_code, std::string_view str_msg)
    -> std::unexpected<Error>;

[[nodiscard]] auto error_text(ErrorCode e_code) -> std::string_view;

struct MergeRange {
  std::uint32_t u4_r1{0};
  std::uint32_t u4_r2{0};
  std::uint32_t u4_c1{0};
  std::uint32_t u4_c2{0};
};

enum class Record : std::uint16_t {
  kFormula = 0x0006,
  kEof = 0x000A,
  kFilePass = 0x002F,
  kDateMode = 0x0022,
  kContinue = 0x003C,
  kWindow1 = 0x003D,
  kCodepage = 0x0042,
  kFont = 0x0031,
  kFontAlt = 0x0231,
  kDefColWidth = 0x0055,
  kColInfo = 0x007D,
  kBoundsheet = 0x0085,
  kMergedCells = 0x00E5,
  kMulRk = 0x00BD,
  kMulBlank = 0x00BE,
  kRString = 0x00D6,
  kXf = 0x00E0,
  kSst = 0x00FC,
  kLabelSst = 0x00FD,
  kBlank = 0x0201,
  kNumber = 0x0203,
  kLabel = 0x0204,
  kBoolErr = 0x0205,
  kString = 0x0207,
  kRow = 0x0208,
  kArray = 0x0221,
  kFormat = 0x041E,
  kRk = 0x027E,
  kFormulaAlt = 0x0406,
  kSharedFmla = 0x04BC,
  kBof = 0x0809,
};

constexpr std::uint32_t kU4SstNone{0xFFFFFFFF};

enum class SheetKind : std::uint8_t {
  kWorksheet = 0x00,
  kChart = 0x02,
};

enum class SheetVisibility : std::uint8_t {
  kVisible = 0x00,
  kHidden = 0x01,
  kVeryHidden = 0x02,
};

struct SheetInfo {
  std::string str_name{};
  std::uint32_t u4_filepos{0};
  SheetKind e_type{SheetKind::kWorksheet};
  SheetVisibility e_visibility{SheetVisibility::kVisible};
};

enum class FontAttr : std::uint16_t {
  kNone = 0x0000,
  kItalic = 0x0002,
  kStrike = 0x0010,
  kOutline = 0x0020,
  kShadow = 0x0040,
};

[[nodiscard]] auto operator|(FontAttr e_a, FontAttr e_b) -> FontAttr;
auto operator|=(FontAttr& e_a, FontAttr e_b) -> FontAttr&;
[[nodiscard]] auto operator&(FontAttr e_a, FontAttr e_b) -> FontAttr;
auto operator&=(FontAttr& e_a, FontAttr e_b) -> FontAttr&;

enum class FontUnderline : std::uint8_t {
  kNone = 0x00,
  kSingle = 0x01,
  kDouble = 0x02,
};

enum class FontEscapement : std::uint16_t {
  kNone = 0x0000,
  kSuperscript = 0x0001,
  kSubscript = 0x0002,
};

struct FontInfo {
  std::string str_name{};
  std::uint16_t u2_height{0};
  FontAttr e_attr{FontAttr::kNone};
  std::uint16_t u2_color{0};
  std::uint16_t u2_bold{0};
  FontEscapement e_escapement{FontEscapement::kNone};
  FontUnderline e_underline{FontUnderline::kNone};
  std::uint8_t u1_family{0};
  std::uint8_t u1_charset{0};
};

struct FormatInfo {
  std::uint16_t u2_index{0};
  std::string str_value{};
};

struct XfInfo {
  std::uint16_t u2_font{0};
  std::uint16_t u2_format{0};
};

enum class CellErr : std::uint8_t {
  kNull = 0x00,
  kDiv0 = 0x07,
  kValue = 0x0F,
  kRef = 0x17,
  kName = 0x1D,
  kNum = 0x24,
  kNA = 0x2A,
  kGettingData = 0x2B,
  kUnknown = 0xFF,
};

struct Cell {
  Record e_id{Record::kBlank};
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  std::uint16_t u2_xf{0};
  std::optional<std::string> opt_str{};
  std::optional<std::string> opt_formula{};
  std::uint32_t u4_sst{kU4SstNone};
  double fp8_value{0.0};
  std::uint32_t u4_colspan{0};
  std::uint32_t u4_rowspan{0};
  bool b_bool{false};
  bool b_err{false};
  CellErr e_errcode{CellErr::kNull};
};

struct RowData {
  std::uint32_t u4_index{0};
  std::vector<Cell> vec_cells{};
};

enum class ColFlags : std::uint16_t {
  kNone = 0x0000,
  kHidden = 0x0001,
  kUserSet = 0x0002,
  kBestFit = 0x0004,
};

[[nodiscard]] auto operator|(ColFlags e_a, ColFlags e_b) -> ColFlags;
auto operator|=(ColFlags& e_a, ColFlags e_b) -> ColFlags&;
[[nodiscard]] auto operator&(ColFlags e_a, ColFlags e_b) -> ColFlags;
auto operator&=(ColFlags& e_a, ColFlags e_b) -> ColFlags&;

struct ColInfoRec {
  std::uint16_t u2_first{0};
  std::uint16_t u2_last{0};
  std::uint16_t u2_width{0};
  std::uint16_t u2_xf{0};
  ColFlags e_flags{ColFlags::kNone};
};

struct Worksheet {
  std::vector<RowData> vec_rows{};
  std::vector<ColInfoRec> vec_colinfo{};
  std::vector<MergeRange> vec_merges{};
  std::uint16_t u2_defcolwidth{0};
  std::uint32_t u4_maxcol{0};
  bool b_empty{true};
};

using FormatAttachment =
    std::unique_ptr<void, std::function<void(void*)>>;

struct Workbook {
  std::vector<std::byte> vec_stream{};
  std::vector<SheetInfo> vec_sheets{};
  std::vector<std::string> vec_sst{};
  std::vector<FontInfo> vec_fonts{};
  std::vector<FormatInfo> vec_formats{};
  std::vector<XfInfo> vec_xfs{};
  FormatAttachment up_attachment{};
  std::uint16_t u2_active_sheet{0};
  std::uint16_t u2_codepage{0};
  bool b_1904{false};
  bool b_biff5{false};
  bool b_xlsx{false};
};

struct CellText {
  std::string str_value{};
  bool b_quoted{false};
};

enum class OpenMode : std::uint8_t {
  kFull,
  kFastRead,
};

auto workbook_set_attachment(Workbook& wb_target, void* p_state,
                             std::function<void(void*)> fn_release) -> void;

[[nodiscard]] auto workbook_attachment(const Workbook& wb_source) -> void*;

[[nodiscard]] auto worksheet_row_count(const Worksheet& ws_source)
    -> std::size_t;

[[nodiscard]] auto worksheet_col_count(const Worksheet& ws_source)
    -> std::size_t;

[[nodiscard]] auto cell_text(const Workbook& wb_source, const Cell& cell_source)
    -> CellText;

[[nodiscard]] auto cell_font(const Workbook& wb_source, const Cell& cell_source)
    -> const FontInfo*;

[[nodiscard]] auto u1_at(std::span<const std::byte> sp_source,
                         std::size_t st_off) -> std::uint8_t;

[[nodiscard]] auto u2_at(std::span<const std::byte> sp_source,
                         std::size_t st_off) -> std::uint16_t;

[[nodiscard]] auto u4_at(std::span<const std::byte> sp_source,
                         std::size_t st_off) -> std::uint32_t;

[[nodiscard]] auto u8_at(std::span<const std::byte> sp_source,
                         std::size_t st_off) -> std::uint64_t;

[[nodiscard]] auto f8_at(std::span<const std::byte> sp_source,
                         std::size_t st_off) -> double;

struct OutBytes {
  std::vector<std::byte> vec_bytes{};
};

auto u1_put(OutBytes& ob_target, std::uint8_t u1_v) -> void;

auto u2_put(OutBytes& ob_target, std::uint16_t u2_v) -> void;

auto u4_put(OutBytes& ob_target, std::uint32_t u4_v) -> void;

auto u8_put(OutBytes& ob_target, std::uint64_t u8_v) -> void;

auto f8_put(OutBytes& ob_target, double fp8_v) -> void;

auto raw_put(OutBytes& ob_target, std::string_view str_v) -> void;

auto u16s_put(OutBytes& ob_target, std::u16string_view str16_v) -> void;

auto bytes_put(OutBytes& ob_target, std::span<const std::byte> sp_source)
    -> void;

auto pad_to(OutBytes& ob_target, std::size_t st_len) -> void;

auto utf8_push(std::string& str_out, std::uint32_t u4_cp) -> void;

auto latin1_push(std::string& str_out, std::uint8_t u1_ch) -> void;

[[nodiscard]] auto decode_utf16_span(std::span<const std::byte> sp_raw)
    -> std::string;

[[nodiscard]] auto decode_latin1_span(std::span<const std::byte> sp_raw)
    -> std::string;

[[nodiscard]] auto decode_8bit_span(std::span<const std::byte> sp_raw,
                                    std::uint16_t u2_codepage)
    -> std::string;

[[nodiscard]] auto encode_utf16(std::string_view str_in) -> std::u16string;

auto encode_utf16_to(std::u16string& str16_out, std::string_view str_in)
    -> void;

[[nodiscard]] auto utf8_valid(std::string_view str_in) -> bool;

[[nodiscard]] auto utf8_next(std::string_view str_in, std::size_t& st_pos)
    -> std::optional<std::uint32_t>;

auto strip_trailing_nulls(std::string& str_io) -> void;

enum class XmlKind : std::uint8_t {
  kNone,
  kElem,
  kEndElem,
  kText,
  kEnd,
};

struct XmlCursor {
  XmlCursor() = default;
  XmlCursor(const XmlCursor&) = delete;
  auto operator=(const XmlCursor&) -> XmlCursor& = delete;
  XmlCursor(XmlCursor&&) = default;
  auto operator=(XmlCursor&&) -> XmlCursor& = default;

  std::vector<std::byte> vec_data{};
  std::string_view str_rest{};
  std::string_view str_name{};
  std::string_view str_value{};
  std::string str_text{};
  std::vector<std::pair<std::string_view, std::string>> vec_attrs{};
  std::vector<std::string_view> vec_open{};
  std::vector<std::pair<std::string_view, int>> vec_ns{};
  std::size_t st_pos{0};
  int i4_depth{0};
  int i4_depth_event{0};
  bool b_bad{false};
  bool b_saw_root{false};
  bool b_root_closed{false};
  bool b_elem_empty{false};
};

[[nodiscard]] auto xml_open(std::span<const std::byte> sp_xml)
    -> Result<XmlCursor>;

[[nodiscard]] auto xml_next(XmlCursor& cur_scan) -> Result<XmlKind>;

[[nodiscard]] auto xml_local_name(const XmlCursor& cur_scan)
    -> std::string_view;

[[nodiscard]] auto xml_value(const XmlCursor& cur_scan) -> std::string_view;

[[nodiscard]] auto xml_attr(const XmlCursor& cur_scan,
                            std::string_view str_name)
    -> std::optional<std::string>;

[[nodiscard]] auto xml_attr_view(const XmlCursor& cur_scan,
                                 std::string_view str_name)
    -> std::optional<std::string_view>;

inline constexpr int kI4XmlDepthMax{256};

[[nodiscard]] auto xml_depth(const XmlCursor& cur_scan) -> int;

[[nodiscard]] auto xml_empty(const XmlCursor& cur_scan) -> bool;

[[nodiscard]] auto xml_had_error(const XmlCursor& cur_scan) -> bool;

[[nodiscard]] auto xml_char_ok(std::uint32_t u4_cp) -> bool;

struct XmlPick3 {
  std::optional<std::string_view> opt_a{};
  std::optional<std::string_view> opt_b{};
  std::optional<std::string_view> opt_c{};
};

[[nodiscard]] auto xml_attr_pick3(const XmlCursor& cur_scan,
                                  std::string_view str_a,
                                  std::string_view str_b,
                                  std::string_view str_c) -> XmlPick3;

[[nodiscard]] auto read_file_bytes(const std::filesystem::path& pth_file)
    -> Result<std::vector<std::byte>>;

[[nodiscard]] auto write_file_bytes(const std::filesystem::path& pth_file,
                                    std::span<const std::byte> sp_data)
    -> Result<void>;

enum class CryptKind : std::uint8_t {
  kNone,
  kXor,
  kRc4,
  kRc4CryptoApi,
};

struct CryptInfo {
  CryptKind e_kind{CryptKind::kNone};
  std::uint16_t u2_xor_verify{0};
  std::array<std::byte, 16> arr_salt{};
  std::array<std::byte, 16> arr_enc_verifier{};
  std::array<std::byte, 20> arr_enc_verifier_hash{};
  std::uint32_t u4_key_bits{128};
};

[[nodiscard]] auto parse_file_pass(std::span<const std::byte> sp_body)
    -> Result<CryptInfo>;

[[nodiscard]] auto verify_password(const CryptInfo& crypt_source,
                                   std::u16string_view str16_pw) -> bool;

[[nodiscard]] auto decrypt_workbook_stream(
    std::vector<std::byte>& vec_stream,
    std::optional<std::u16string_view> opt_pw) -> Result<void>;

[[nodiscard]] auto encrypt_workbook_stream(std::vector<std::byte>& vec_stream,
                                           std::u16string_view str16_pw)
    -> Result<void>;

[[nodiscard]] auto make_file_pass_record(std::u16string_view str16_pw)
    -> Result<std::vector<std::byte>>;

[[nodiscard]] auto rc4_block_key(std::span<const std::byte> sp_pw16,
                                 std::span<const std::byte> sp_salt,
                                 std::uint32_t u4_block)
    -> std::array<std::byte, 16>;

[[nodiscard]] auto xor_verify_word(std::u16string_view str16_pw)
    -> std::uint16_t;

enum class OoxmlCryptKind : std::uint8_t {
  kNone,
  kAgile,
  kStandard,
};

[[nodiscard]] auto ooxml_decrypt(std::span<const std::byte> sp_info,
                                 std::span<const std::byte> sp_pkg,
                                 std::string_view str_password)
    -> Result<std::vector<std::byte>>;

[[nodiscard]] auto ooxml_probe_kind(std::span<const std::byte> sp_info)
    -> Result<OoxmlCryptKind>;

[[nodiscard]] auto ooxml_agile_key(std::span<const std::byte> sp_pw_salt,
                                   std::string_view str_hash_name,
                                   std::uint32_t u4_spin, std::uint32_t u4_keybits,
                                   std::span<const std::byte> sp_enc_key_value,
                                   std::string_view str_password)
    -> Result<std::vector<std::byte>>;

[[nodiscard]] auto ooxml_standard_key(std::span<const std::byte> sp_salt,
                                      std::uint32_t u4_keybits,
                                      std::string_view str_password)
    -> Result<std::vector<std::byte>>;

enum class HashKind : std::uint8_t {
  kMd5,
  kSha1,
  kSha256,
  kSha512,
};

inline constexpr std::size_t kStHashDigestMax{64};

struct HashCtx;

struct HashCtxFree {
  auto operator()(HashCtx* p_ctx) const noexcept -> void;
};

using HashHandle = std::unique_ptr<HashCtx, HashCtxFree>;

struct HashDigest {
  std::array<std::byte, kStHashDigestMax> arr_bytes{};
  std::size_t st_size{0};
};

[[nodiscard]] auto hash_size(HashKind e_kind) -> std::size_t;

[[nodiscard]] auto hash_new(HashKind e_kind) -> HashHandle;

auto hash_update(HashCtx& hash_ctx, std::span<const std::byte> sp_data) -> void;

auto hash_final(HashCtx& hash_ctx, HashDigest& dig_out) -> void;

struct AesCtx;

struct AesCtxFree {
  auto operator()(AesCtx* p_ctx) const noexcept -> void;
};

using AesHandle = std::unique_ptr<AesCtx, AesCtxFree>;

[[nodiscard]] auto aes_new(std::span<const std::byte> sp_key) -> AesHandle;

auto aes_ecb_dec(AesCtx& aes_ctx, std::span<const std::byte> sp_in,
                 std::span<std::byte> sp_out) -> void;

auto aes_ecb_enc(AesCtx& aes_ctx, std::span<const std::byte> sp_in,
                 std::span<std::byte> sp_out) -> void;

struct Rc4Ctx;

struct Rc4CtxFree {
  auto operator()(Rc4Ctx* p_ctx) const noexcept -> void;
};

using Rc4Handle = std::unique_ptr<Rc4Ctx, Rc4CtxFree>;

[[nodiscard]] auto rc4_new(std::span<const std::byte> sp_key) -> Rc4Handle;

auto rc4_keystream(Rc4Ctx& rc4_ctx, std::span<std::uint8_t> sp_out) -> void;

[[nodiscard]] auto rc4_next(Rc4Ctx& rc4_ctx) -> std::uint8_t;
}

namespace cppxls::core {

[[nodiscard]] auto fn_local_of(const XmlCursor& cur_scan,
                               std::string_view str_raw, bool b_attr)
    -> std::string_view;

[[nodiscard]] auto fn_pw16_units(std::u16string_view str16_pw)
    -> std::vector<std::byte>;

}
