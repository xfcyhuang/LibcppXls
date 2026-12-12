export module cppxls.xlsx;

import std;
import cppxls.core;

export namespace cppxls::xlsx {

enum class ZipMethod : std::uint16_t {
  kStore = 0,
  kDeflate = 8,
};

struct ZipEntry {
  std::string str_name{};
  ZipMethod e_method{ZipMethod::kStore};
  std::uint32_t u4_crc{0};
  std::uint32_t u4_size_comp{0};
  std::uint32_t u4_size_uncomp{0};
  std::uint32_t u4_local_off{0};
};

struct ZipFile {
  std::vector<std::byte> vec_data{};
  std::vector<ZipEntry> vec_entries{};
  std::vector<std::string> vec_lower{};
};

[[nodiscard]] auto zip_open_owned(std::vector<std::byte> vec_data)
    -> core::Result<ZipFile>;

[[nodiscard]] auto zip_find(const ZipFile& zf_source, std::string_view str_name)
    -> const ZipEntry*;

[[nodiscard]] auto zip_read(const ZipFile& zf_source,
                            const ZipEntry& entry_source)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto zip_read_named(const ZipFile& zf_source,
                                  std::string_view str_name)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto looks_like_zip(std::span<const std::byte> sp_data) -> bool;

[[nodiscard]] auto looks_like_xlsx(std::span<const std::byte> sp_data) -> bool;

[[nodiscard]] auto load_xlsx(std::vector<std::byte> vec_zip,
                             core::OpenMode e_mode)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_xlsx_file(
    const std::filesystem::path& pth_file,
    core::OpenMode e_mode = core::OpenMode::kFull,
    std::string_view str_password = {}) -> core::Result<core::Workbook>;

[[nodiscard]] auto open_xlsx_buffer(
    std::span<const std::byte> sp_data,
    core::OpenMode e_mode = core::OpenMode::kFull,
    std::string_view str_password = {}) -> core::Result<core::Workbook>;

[[nodiscard]] auto open_xlsx_owned(
    std::vector<std::byte> vec_data,
    core::OpenMode e_mode = core::OpenMode::kFull,
    std::string_view str_password = {}) -> core::Result<core::Workbook>;

[[nodiscard]] auto parse_xlsx_worksheet(const core::Workbook& wb_source,
                                        std::size_t st_idx)
    -> core::Result<core::Worksheet>;

[[nodiscard]] auto load_styles_numfmt(
    const ZipFile& zf_source, std::string_view str_part,
    std::vector<core::FormatInfo>& vec_formats,
    std::vector<core::XfInfo>& vec_xfs) -> core::Result<void>;

[[nodiscard]] auto xlsx_container_to_zip(std::vector<std::byte> vec_data,
                                         std::string_view str_password)
    -> core::Result<std::vector<std::byte>>;

struct SeqCell {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  core::Record e_id{core::Record::kBlank};
  double fp8_value{0.0};
  std::string_view str_text{};
  std::string_view str_formula{};
  core::CellErr e_errcode{core::CellErr::kNull};
  std::uint16_t u2_xf{0};
  bool b_bool{false};
  bool b_err{false};
  bool b_text{false};
};

struct SeqStream {
  std::vector<std::byte> vec_zip{};
  std::vector<std::byte> vec_part{};
  std::vector<std::string> vec_sst{};
  std::vector<std::string> vec_sheet_names{};
  std::vector<std::string> vec_sheet_parts{};
  std::vector<bool> vec_worksheet{};
  std::vector<core::FormatInfo> vec_formats{};
  std::vector<core::XfInfo> vec_xfs{};
  std::optional<ZipFile> opt_zf{};
  std::optional<core::XmlCursor> opt_cur{};
  std::string str_scratch{};
  std::string str_scratch_f{};
  std::size_t st_sheet{0};
  std::uint32_t u4_row_cur{0};
  std::uint32_t u4_next_row{0};
  std::uint32_t u4_next_col{0};
  bool b_in_sheet{false};
  bool b_sheet_done{false};
  bool b_root_closed{false};
  bool b_1904{false};
  bool b_needs_full_path{false};
  bool b_in_data{false};
  bool b_in_row{false};
};

[[nodiscard]] auto seq_open_file(const std::filesystem::path& pth_file,
                                 std::string_view str_password = {})
    -> core::Result<SeqStream>;

[[nodiscard]] auto seq_open_buffer(std::span<const std::byte> sp_data,
                                   std::string_view str_password = {})
    -> core::Result<SeqStream>;

[[nodiscard]] auto seq_open_owned(std::vector<std::byte> vec_data,
                                  std::string_view str_password = {})
    -> core::Result<SeqStream>;

[[nodiscard]] auto seq_sheet_next(SeqStream& stream_state)
    -> core::Result<std::optional<std::string_view>>;

[[nodiscard]] auto seq_cell_next(SeqStream& stream_state)
    -> core::Result<std::optional<SeqCell>>;

struct ReadOnlyBook {
  SeqStream stream_pkg{};
  std::deque<std::string> vec_texts{};
  std::optional<core::Workbook> opt_wb_full{};
  std::vector<std::optional<core::Worksheet>> vec_ws_fallback{};
};

struct ReadOnlyCursor {
  std::vector<SeqCell> vec_stage{};
  std::string_view str_sheet_name{};
  std::size_t st_sheet{0};
  std::size_t st_next{0};
  std::size_t st_fallbacks{0};
};

[[nodiscard]] auto readonly_open_file(
    const std::filesystem::path& pth_file,
    std::string_view str_password = {}) -> core::Result<ReadOnlyBook>;

[[nodiscard]] auto readonly_open_buffer(
    std::span<const std::byte> sp_data,
    std::string_view str_password = {}) -> core::Result<ReadOnlyBook>;

[[nodiscard]] auto readonly_open_owned(std::vector<std::byte> vec_data,
                                       std::string_view str_password = {})
    -> core::Result<ReadOnlyBook>;

[[nodiscard]] auto readonly_sheet_next(ReadOnlyBook& rbook_state,
                                       ReadOnlyCursor& rocur_state)
    -> core::Result<bool>;

template <typename Fn>
[[nodiscard]] auto readonly_consume(ReadOnlyBook& rbook_source, Fn fn_on_cell)
    -> core::Result<std::size_t> {
  ReadOnlyCursor rocur_state{};
  std::size_t st_count{0};
  while (true) {
    auto res_next{readonly_sheet_next(rbook_source, rocur_state)};
    if (!res_next) {
      return std::unexpected{res_next.error()};
    }
    if (!*res_next) {
      return st_count;
    }
    for (const SeqCell& scell_cur : rocur_state.vec_stage) {
      if (!fn_on_cell(rocur_state.st_sheet, rocur_state.str_sheet_name,
                      scell_cur)) {
        return st_count;
      }
      ++st_count;
    }
  }
}

enum class WriteKind : std::uint8_t {
  kNumber,
  kText,
  kBool,
  kError,
};

struct WriteCell {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  WriteKind e_kind{WriteKind::kNumber};
  double fp8_value{0.0};
  std::string str_text{};
  core::CellErr e_errcode{core::CellErr::kNull};
};

struct WriteSheet {
  std::string str_name{};
  core::SheetVisibility e_visibility{core::SheetVisibility::kVisible};
  std::vector<WriteCell> vec_cells{};
};

struct WriteWorkbook {
  std::vector<WriteSheet> vec_sheets{};
  bool b_1904{false};
};

[[nodiscard]] auto write_workbook_bytes(const WriteWorkbook& wwb_source)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto write_workbook_file(const std::filesystem::path& pth_file,
                                       const WriteWorkbook& wwb_source)
    -> core::Result<void>;

namespace detail {

struct ZipItem {
  std::string str_name{};
  std::string str_data{};
};

[[nodiscard]] auto zip_pack(std::vector<ZipItem> vec_items,
                            std::uint64_t u8_field_max)
    -> core::Result<std::vector<std::byte>>;

}
}

namespace cppxls::xlsx {

[[nodiscard]] auto fn_skip_subtree(core::XmlCursor& cur_scan)
    -> core::Result<void>;

[[nodiscard]] auto fn_read_text(core::XmlCursor& cur_scan)
    -> core::Result<std::string>;

auto fn_attr_u32(const core::XmlCursor& cur_scan, std::string_view str_name,
                 std::optional<std::uint32_t>& opt_out) -> void;

auto fn_attr_fp(const core::XmlCursor& cur_scan, std::string_view str_name,
                std::optional<double>& opt_out) -> void;

[[nodiscard]] auto fn_read_part(const ZipFile& zf_source,
                                std::string_view str_name)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto fn_root(core::XmlCursor& cur_scan) -> core::Result<void>;

[[nodiscard]] auto fn_err_code(std::string_view str_err) -> core::CellErr;

[[nodiscard]] auto fn_err_text(core::CellErr e_code) -> const char*;

[[nodiscard]] auto fn_xml_open_part(const ZipFile& zf_source,
                                    std::string_view str_part)
    -> core::Result<core::XmlCursor>;

[[nodiscard]] auto
fn_walk_content_types(core::XmlCursor& cur_scan,
                      std::map<std::string, std::string>& map_types)
    -> core::Result<void>;

[[nodiscard]] auto fn_walk_rels(core::XmlCursor& cur_scan,
                                std::map<std::string, std::string>& map_rels)
    -> core::Result<void>;

[[nodiscard]] auto fn_walk_sst(core::XmlCursor& cur_scan,
                               std::vector<std::string>& vec_sst)
    -> core::Result<void>;

[[nodiscard]] auto fn_check_password(std::string_view str_password)
    -> core::Result<void>;

[[nodiscard]] auto fn_read_file_pw(const std::filesystem::path& pth_file,
                                   std::string_view str_password)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto fn_pkg_to_zip(std::vector<std::byte> vec_data,
                                 std::string_view str_password)
    -> core::Result<std::vector<std::byte>>;

struct XlsxState {
  ZipFile zf_cache{};
  std::vector<std::string> vec_parts{};
};

struct BookParts {
  std::map<std::string, std::string> map_types{};
  std::vector<std::string> vec_names{};
  std::vector<std::string> vec_parts{};
  std::vector<bool> vec_worksheet{};
  bool b_1904{false};
};

[[nodiscard]] auto fn_book_parts(const ZipFile& zf_source,
                                BookParts& bparts_target)
    -> core::Result<void>;

[[nodiscard]] auto fn_xlsx_state(const core::Workbook& wb_source)
    -> const XlsxState*;

}
