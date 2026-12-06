export module cppxls.ole;

import std;
import cppxls.core;

export namespace cppxls::ole {

enum class OleEntryKind : std::uint8_t {
  kInvalid = 0x00,
  kStorage = 0x01,
  kStream = 0x02,
  kLockBytes = 0x03,
  kProperty = 0x04,
  kRoot = 0x05,
};

struct OleEntry {
  std::string str_name;
  OleEntryKind e_type{OleEntryKind::kInvalid};
  std::uint32_t u4_start{0};
  std::uint64_t u8_size{0};
};

struct OleFile {
  std::vector<std::byte> vec_data;
  std::size_t st_sector{512};
  std::size_t st_mini{64};
  std::vector<std::uint32_t> vec_fat;
  std::vector<std::uint32_t> vec_minifat;
  std::vector<OleEntry> vec_entries;
  std::uint32_t u4_root_start{0xFFFFFFFE};
  std::uint64_t u8_root_size{0};
};

[[nodiscard]] auto open_file(const std::filesystem::path& pth_file)
    -> core::Result<OleFile>;

[[nodiscard]] auto open_buffer(std::span<const std::byte> sp_data)
    -> core::Result<OleFile>;

[[nodiscard]] auto open_owned(std::vector<std::byte> vec_data)
    -> core::Result<OleFile>;

[[nodiscard]] auto read_stream(const OleFile& ole, std::string_view str_name)
    -> core::Result<std::vector<std::byte>>;

[[nodiscard]] auto build_cfb(std::string_view str_stream_name,
                             std::vector<std::byte> vec_stream)
    -> core::Result<std::vector<std::byte>>;
}
