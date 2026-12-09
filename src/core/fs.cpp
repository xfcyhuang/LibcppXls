module cppxls.core;

import std;

namespace cppxls::core {

auto read_file_bytes(const std::filesystem::path& pth_file)
    -> Result<std::vector<std::byte>> {
  std::ifstream fs_in{pth_file, std::ios::binary};
  if (!fs_in) {
    return fail(ErrorCode::kOpen, "unable to open file");
  }
  fs_in.seekg(0, std::ios::end);
  const std::streamoff st_len{fs_in.tellg()};
  fs_in.seekg(0, std::ios::beg);
  if (st_len < 0) {
    return fail(ErrorCode::kRead, "unable to stat file");
  }
  std::vector<std::byte> vec_data(static_cast<std::size_t>(st_len));
  if (st_len > 0) {
    fs_in.read(reinterpret_cast<char*>(vec_data.data()), st_len);
    if (fs_in.gcount() != st_len) {
      return fail(ErrorCode::kRead, "short read");
    }
  }
  return vec_data;
}

namespace {

auto temp_suffix() -> std::string {
  std::random_device rnd_entropy{};
  std::array<char, 32> arr_buf{};
  std::string str_out{};
  for (int i4_part{0}; i4_part < 2; ++i4_part) {
    const auto res_hex{std::to_chars(
        arr_buf.data(), std::to_address(arr_buf.end()), rnd_entropy(), 16)};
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
      std::error_code ec_cleanup{};
      std::filesystem::remove(pth_tmp, ec_cleanup);
      return fail(ErrorCode::kWrite, "short write");
    }
  }
  std::error_code ec_rename{};
  std::filesystem::rename(pth_tmp, pth_file, ec_rename);
  if (ec_rename) {
    std::error_code ec_cleanup{};
    std::filesystem::remove(pth_tmp, ec_cleanup);
    return fail(ErrorCode::kWrite, "unable to replace file");
  }
  return {};
}

}
