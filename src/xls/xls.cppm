export module cppxls.xls;

import std;
import cppxls.core;
import cppxls.ole;

export namespace cppxls::xls {

[[nodiscard]] auto read_workbook_stream(const ole::OleFile& ole_file)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto open_workbook_file(const std::filesystem::path& pth_file)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_buffer(std::span<const std::byte> sp_data)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_owned(std::vector<std::byte> vec_data)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_file(const std::filesystem::path& pth_file,
                                      core::OpenMode e_mode)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_buffer(std::span<const std::byte> sp_data,
                                        core::OpenMode e_mode)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_owned(std::vector<std::byte> vec_data,
                                       core::OpenMode e_mode)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_file(const std::filesystem::path& pth_file,
                                      std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_buffer(std::span<const std::byte> sp_data,
                                        std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_owned(std::vector<std::byte> vec_data,
                                       std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_file(const std::filesystem::path& pth_file,
                                      core::OpenMode e_mode,
                                      std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_buffer(std::span<const std::byte> sp_data,
                                        core::OpenMode e_mode,
                                        std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto open_workbook_owned(std::vector<std::byte> vec_data,
                                       core::OpenMode e_mode,
                                       std::string_view str_password)
    -> core::Result<core::Workbook>;

[[nodiscard]] auto parse_worksheet(const core::Workbook& wb, std::size_t st_idx)
    -> core::Result<core::Worksheet>;

struct WriteFont {
  std::string str_name{};
  std::uint16_t u2_height{200};
  core::FontAttr e_attr{core::FontAttr::kNone};
  std::uint16_t u2_color{0};
  std::uint16_t u2_bold{0x0190};
  core::FontEscapement e_escapement{core::FontEscapement::kNone};
  core::FontUnderline e_underline{core::FontUnderline::kNone};
  std::uint8_t u1_family{0};
  std::uint8_t u1_charset{0};
};

struct WriteCell {
  std::uint32_t u4_row{0};
  std::uint32_t u4_col{0};
  std::uint16_t u2_font{0};
  std::optional<std::string> opt_str{};
  std::optional<std::string> opt_formula{};
  double fp8_value{0.0};
};

struct WriteSheet {
  std::string str_name{};
  std::vector<WriteCell> vec_cells{};
  std::vector<core::MergeRange> vec_merges{};
};

struct WriteWorkbook {
  std::vector<WriteSheet> vec_sheets{};
  std::vector<WriteFont> vec_fonts{};
};

enum class SaveMode : std::uint8_t {
  eFull,
  eFastWrite,
};

[[nodiscard]] auto write_workbook_bytes(const WriteWorkbook& wb)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto write_workbook_file(const std::filesystem::path& pth_file,
                                       const WriteWorkbook& wb)
    -> core::Result<void>;

[[nodiscard]] auto write_workbook_bytes(const WriteWorkbook& wb,
                                        SaveMode e_mode)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto write_workbook_file(const std::filesystem::path& pth_file,
                                       const WriteWorkbook& wb,
                                       SaveMode e_mode) -> core::Result<void>;

[[nodiscard]] auto write_workbook_bytes(const WriteWorkbook& wb,
                                        std::string_view str_password)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto write_workbook_file(const std::filesystem::path& pth_file,
                                       const WriteWorkbook& wb,
                                       std::string_view str_password)
    -> core::Result<void>;

[[nodiscard]] auto write_workbook_bytes(const WriteWorkbook& wb,
                                        SaveMode e_mode,
                                        std::string_view str_password)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto write_workbook_file(const std::filesystem::path& pth_file,
                                       const WriteWorkbook& wb,
                                       SaveMode e_mode,
                                       std::string_view str_password)
    -> core::Result<void>;
}

namespace cppxls::xls {

struct RecView {
  core::Record e_id{core::Record::kEof};
  std::span<const std::byte> sp_body{};
};

struct RecCursor {
  std::span<const std::byte> sp_stream{};
  std::size_t st_pos{0};
  bool b_bad{false};
};

constexpr std::size_t kStRecHeader = 4;

auto rec_next(RecCursor& cur) -> std::optional<RecView>;

struct StrSource {
  std::span<const std::byte> sp_stream{};
  std::size_t st_next{0};
  std::span<const std::byte> sp_cur{};
  std::size_t st_pos{0};
  bool b_unicode{false};
  bool b_bad{false};
  bool b_chars{false};
};

auto read_xl_string(StrSource& src, std::uint16_t u2_cch,
                    std::uint8_t u1_flags) -> std::string;

auto src_get_u8(StrSource& src) -> std::optional<std::uint8_t>;

auto src_get_u2(StrSource& src) -> std::optional<std::uint16_t>;

}
