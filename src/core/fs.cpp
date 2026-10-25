import std;

#include "core/fs.hpp"

namespace cppxls::core {

auto read_file_bytes(const std::filesystem::path& pth_file)
    -> Result<std::vector<std::byte>> {
  std::ifstream fs_in{pth_file, std::ios::binary};
  if (!fs_in) {
    return fail(ErrorCode::kOpen, "unable to open file");
  }
  fs_in.seekg(0, std::ios::end);
  const std::streamoff kst_len{fs_in.tellg()};
  fs_in.seekg(0, std::ios::beg);
  if (kst_len < 0) {
    return fail(ErrorCode::kRead, "unable to stat file");
  }
  std::vector<std::byte> vec_data(static_cast<std::size_t>(kst_len));
  if (kst_len > 0) {
    fs_in.read(reinterpret_cast<char*>(vec_data.data()), kst_len);
    if (fs_in.gcount() != kst_len) {
      return fail(ErrorCode::kRead, "short read");
    }
  }
  return vec_data;
}

namespace {

auto temp_suffix() -> std::string {
  std::random_device rnd{};
  std::array<char, 32> arr_buf{};
  std::string str_out;
  for (int i{0}; i < 2; ++i) {
    const auto res_hex{std::to_chars(arr_buf.data(),
                                     arr_buf.data() + arr_buf.size(),
                                     rnd(), 16)};
    str_out.append(arr_buf.data(),
                   static_cast<std::size_t>(res_hex.ptr - arr_buf.data()));
  }
  return str_out;
}

}

auto write_file_bytes(const std::filesystem::path& pth_file,
                      std::span<const std::byte> sp_data) -> Result<void> {
  std::filesystem::path pth_tmp{pth_file};
  pth_tmp += "." + temp_suffix() + ".tmp";
  {
    std::ofstream fs_out{pth_tmp, std::ios::binary | std::ios::trunc};
    if (!fs_out) {
      return fail(ErrorCode::kOpen, "unable to open file");
    }
    if (!sp_data.empty()) {
      fs_out.write(reinterpret_cast<const char*>(sp_data.data()),
                   static_cast<std::streamsize>(sp_data.size()));
    }
    fs_out.close();
    if (!fs_out) {
      std::error_code ec_cleanup;
      std::filesystem::remove(pth_tmp, ec_cleanup);
      return fail(ErrorCode::kWrite, "short write");
    }
  }
  std::error_code ec_rename{};
  std::filesystem::rename(pth_tmp, pth_file, ec_rename);
  if (ec_rename) {
    std::error_code ec_cleanup;
    std::filesystem::remove(pth_tmp, ec_cleanup);
    return fail(ErrorCode::kWrite, "unable to replace file");
  }
  return {};
}

}
