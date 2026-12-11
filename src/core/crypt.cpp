module cppxls.core;

import std;

namespace cppxls::core {

namespace {

constexpr std::size_t kStRc4Block = 1024;
constexpr std::uint16_t kU2RecEof = 0x000A;
constexpr std::uint16_t kU2RecFilePass = 0x002F;
constexpr std::uint16_t kU2RecInterfaceHdr = 0x00E1;
constexpr std::uint16_t kU2RecRrdHead = 0x0138;
constexpr std::uint16_t kU2RecUsrExcl = 0x0194;
constexpr std::uint16_t kU2RecFileLock = 0x0195;
constexpr std::uint16_t kU2RecRrdInfo = 0x0196;
constexpr std::uint16_t kU2RecBoundsheet = 0x0085;
constexpr std::uint16_t kU2RecBof = 0x0809;
constexpr std::size_t kStPwUnitsMax = 255;
constexpr std::size_t kStXorPwUnitsMax = 15;

constexpr std::array<std::uint8_t, 15> kArrXorPad{
    0xBB, 0xFF, 0xFF, 0xBA, 0xFF, 0xFF, 0xB9, 0x80, 0x00, 0xBE, 0x0F,
    0x00, 0xBF, 0x0F, 0x00};

constexpr std::array<std::uint16_t, 15> kArrXorInitial{
    0xE1F0, 0x1D0F, 0xCC9C, 0x84C0, 0x110C, 0x0E10, 0xF1CE, 0x313E, 0x1872,
    0xE139, 0xD40F, 0x84F9, 0x280C, 0xA96A, 0x4EC3};

constexpr std::array<std::uint16_t, 105> kArrXorMatrix{
    0xAEFC, 0x4DD9, 0x9BB2, 0x2745, 0x4E8A, 0x9D14, 0x2A09, 0x7B61, 0xF6C2,
    0xFDA5, 0xEB6B, 0xC6F7, 0x9DCF, 0x2BBF, 0x4563, 0x8AC6, 0x05AD, 0x0B5A,
    0x16B4, 0x2D68, 0x5AD0, 0x0375, 0x06EA, 0x0DD4, 0x1BA8, 0x3750, 0x6EA0,
    0xDD40, 0xD849, 0xA0B3, 0x5147, 0xA28E, 0x553D, 0xAA7A, 0x44D5, 0x6F45,
    0xDE8A, 0xAD35, 0x4A4B, 0x9496, 0x390D, 0x721A, 0xEB23, 0xC667, 0x9CEF,
    0x29FF, 0x53FE, 0xA7FC, 0x5FD9, 0x47D3, 0x8FA6, 0x0F6D, 0x1EDA, 0x3DB4,
    0x7B68, 0xF6D0, 0xB861, 0x60E3, 0xC1C6, 0x93AD, 0x377B, 0x6EF6, 0xDDEC,
    0x45A0, 0x8B40, 0x06A1, 0x0D42, 0x1A84, 0x3508, 0x6A10, 0xAA51, 0x4483,
    0x8906, 0x022D, 0x045A, 0x08B4, 0x1168, 0x76B4, 0xED68, 0xCAF1, 0x85C3,
    0x1BA7, 0x374E, 0x6E9C, 0x3730, 0x6E60, 0xDCC0, 0xA9A1, 0x4363, 0x86C6,
    0x1DAD, 0x3331, 0x6662, 0xCCC4, 0x89A9, 0x0373, 0x06E6, 0x0DCC, 0x1021,
    0x2042, 0x4084, 0x8108, 0x1231, 0x2462, 0x48C4};

auto md5_span(std::span<const std::byte> sp_a, std::span<const std::byte> sp_b,
              std::span<const std::byte> sp_c = {})
    -> std::array<std::byte, 16> {
  HashHandle up_ctx{hash_new(HashKind::kMd5)};
  for (const std::span<const std::byte> sp_part : {sp_a, sp_b, sp_c}) {
    if (!sp_part.empty()) {
      hash_update(*up_ctx, sp_part);
    }
  }
  HashDigest dig_md5{};
  hash_final(*up_ctx, dig_md5);
  std::array<std::byte, 16> arr_out{};
  std::ranges::copy(
      std::span<const std::byte>{dig_md5.arr_bytes}.first(arr_out.size()),
      arr_out.begin());
  return arr_out;
}

auto sha1_span(std::span<const std::byte> sp_a, std::span<const std::byte> sp_b)
    -> std::array<std::byte, 20> {
  HashHandle up_ctx{hash_new(HashKind::kSha1)};
  for (const std::span<const std::byte> sp_part : {sp_a, sp_b}) {
    if (!sp_part.empty()) {
      hash_update(*up_ctx, sp_part);
    }
  }
  HashDigest dig_sha1{};
  hash_final(*up_ctx, dig_sha1);
  std::array<std::byte, 20> arr_out{};
  std::ranges::copy(
      std::span<const std::byte>{dig_sha1.arr_bytes}.first(arr_out.size()),
      arr_out.begin());
  return arr_out;
}

auto capi_block_key(std::span<const std::byte> sp_pw16,
                    std::span<const std::byte> sp_salt,
                    std::uint32_t u4_block) -> std::array<std::byte, 20> {
  const std::array<std::byte, 4> arr_block{
      static_cast<std::byte>(u4_block & 0xFF),
      static_cast<std::byte>((u4_block >> 8) & 0xFF),
      static_cast<std::byte>((u4_block >> 16) & 0xFF),
      static_cast<std::byte>((u4_block >> 24) & 0xFF)};
  const std::array<std::byte, 20> arr_h0{
      sha1_span(sp_salt, sp_pw16)};
  return sha1_span(arr_h0, arr_block);
}

struct Rc4Key {
  std::array<std::byte, 20> arr_bytes{};
  std::size_t st_len{0};
};

[[nodiscard]] auto fn_rc4_key(const CryptInfo& crypt_source,
                              std::span<const std::byte> sp_pw,
                              std::uint32_t u4_block) -> Rc4Key {
  Rc4Key key_out{};
  if (crypt_source.e_kind == CryptKind::kRc4) {
    const std::array<std::byte, 16> arr_key16{
        rc4_block_key(sp_pw, crypt_source.arr_salt, u4_block)};
    std::copy(arr_key16.begin(), arr_key16.end(), key_out.arr_bytes.begin());
    key_out.st_len = 16;
  } else {
    key_out.arr_bytes = capi_block_key(sp_pw, crypt_source.arr_salt, u4_block);
    key_out.st_len = crypt_source.u4_key_bits / 8;
    if (crypt_source.u4_key_bits == 40) {
      key_out.st_len = 16;
      std::ranges::fill(std::span<std::byte>{key_out.arr_bytes}.subspan(5),
                        std::byte{0});
    }
  }
  return key_out;
}

struct CipherRun {
  std::size_t st_off{0};
  std::size_t st_len{0};
  bool b_tail{false};
};

auto is_plain_record(std::uint16_t u2_id) -> bool {
  switch (u2_id) {
    case kU2RecBof:
    case kU2RecFilePass:
    case kU2RecInterfaceHdr:
    case kU2RecRrdHead:
    case kU2RecUsrExcl:
    case kU2RecFileLock:
    case kU2RecRrdInfo:
      return true;
    default:
      return false;
  }
}

auto collect_runs(const std::vector<std::byte>& vec_stream)
    -> std::vector<CipherRun> {
  std::vector<CipherRun> vec_runs{};
  std::size_t st_pos{0};
  const std::size_t st_size{vec_stream.size()};
  while (st_pos + 4 <= st_size) {
    const std::uint16_t u2_id{u2_at(vec_stream, st_pos)};
    const std::uint16_t u2_len{u2_at(vec_stream, st_pos + 2)};
    const std::size_t st_body{st_pos + 4};
    if (st_body + u2_len > st_size) {
      break;
    }
    if (is_plain_record(u2_id)) {
      st_pos = st_body + u2_len;
      continue;
    }
    if (u2_id == kU2RecBoundsheet && u2_len >= 4) {
      vec_runs.push_back(
          CipherRun{st_body + 4, static_cast<std::size_t>(u2_len) - 4, true});
    } else {
      vec_runs.push_back(CipherRun{st_body, u2_len, false});
    }
    st_pos = st_body + u2_len;
  }
  return vec_runs;
}

auto apply_rc4(std::vector<std::byte>& vec_stream,
               const CryptInfo& crypt_source, std::u16string_view str16_pw)
    -> void {
  const std::vector<std::byte> vec_pw{fn_pw16_units(str16_pw)};
  std::vector<std::uint8_t> vec_mask(vec_stream.size(), 0);
  for (const CipherRun& crun_cipher : collect_runs(vec_stream)) {
    std::fill(
        vec_mask.begin() + static_cast<std::ptrdiff_t>(crun_cipher.st_off),
        vec_mask.begin() + static_cast<std::ptrdiff_t>(crun_cipher.st_off +
                                                       crun_cipher.st_len),
        1);
  }
  const std::size_t st_size{vec_stream.size()};
  for (std::size_t st_block{0}; st_block * kStRc4Block < st_size; ++st_block) {
    const Rc4Key key_block{
        fn_rc4_key(crypt_source, vec_pw, static_cast<std::uint32_t>(st_block))};
    const std::size_t st_end{std::min((st_block + 1) * kStRc4Block, st_size)};
    const std::size_t st_take{st_end - st_block * kStRc4Block};
    std::array<std::uint8_t, kStRc4Block> arr_ks{};
    Rc4Handle up_rc4{
        rc4_new(std::span<const std::byte>{key_block.arr_bytes}.first(
            key_block.st_len))};
    rc4_keystream(*up_rc4, std::span<std::uint8_t>{arr_ks}.first(st_take));
    for (std::size_t st_o{st_block * kStRc4Block}; st_o < st_end; ++st_o) {
      if (vec_mask[st_o] != 0) {
        vec_stream[st_o] =
            vec_stream[st_o] ^
            static_cast<std::byte>(arr_ks[st_o - st_block * kStRc4Block]);
      }
    }
  }
}

auto ror5(std::uint8_t u1_v) -> std::uint8_t {
  return static_cast<std::uint8_t>((u1_v >> 5) | (u1_v << 3));
}

auto xor_key_method1(std::u16string_view str16_pw) -> std::uint16_t {
  const std::size_t st_len{str16_pw.empty() ? 1 : str16_pw.size()};
  std::uint16_t u2_key{kArrXorInitial.at(st_len - 1)};
  std::size_t st_elem{0x68};
  for (std::size_t st_c{str16_pw.size()}; st_c-- > 0;) {
    std::uint32_t u4_ch{str16_pw[st_c]};
    for (int i4_bit{0}; i4_bit < 7; ++i4_bit) {
      if ((u4_ch & 0x40) != 0) {
        u2_key = static_cast<std::uint16_t>(u2_key ^ kArrXorMatrix.at(st_elem));
      }
      u4_ch = (u4_ch << 1) & 0xFF;
      st_elem -= 1;
    }
  }
  return u2_key;
}

auto xor_array_method1(std::u16string_view str16_pw)
    -> std::array<std::uint8_t, 16> {
  const std::uint16_t u2_key{xor_key_method1(str16_pw)};
  const std::uint8_t u1_key_hi{static_cast<std::uint8_t>(u2_key >> 8)};
  const std::uint8_t u1_key_lo{static_cast<std::uint8_t>(u2_key & 0xFF)};
  std::array<std::uint8_t, 16> arr_out{};
  std::size_t st_index{str16_pw.size()};
  const auto fn_ror{[](std::uint32_t u4_a, std::uint8_t u1_b) -> std::uint8_t {
    const std::uint32_t u4_x{u4_a ^ u1_b};
    return static_cast<std::uint8_t>(((u4_x >> 1) | (u4_x << 7)) & 0xFF);
  }};
  if (st_index % 2 == 1) {
    arr_out[st_index] = fn_ror(kArrXorPad[0], u1_key_hi);
    st_index -= 1;
    arr_out[st_index] = fn_ror(str16_pw[st_index], u1_key_lo);
  }
  while (st_index > 0) {
    st_index -= 1;
    arr_out[st_index] = fn_ror(str16_pw[st_index], u1_key_hi);
    st_index -= 1;
    arr_out[st_index] = fn_ror(str16_pw[st_index], u1_key_lo);
  }
  std::size_t st_pad{15 - str16_pw.size()};
  std::size_t st_out{15};
  while (st_pad > 0) {
    arr_out[st_out] = fn_ror(kArrXorPad[st_pad], u1_key_hi);
    st_out -= 1;
    st_pad -= 1;
    arr_out[st_out] = fn_ror(kArrXorPad[st_pad], u1_key_lo);
    st_out -= 1;
    if (st_pad == 0) {
      break;
    }
    st_pad -= 1;
  }
  return arr_out;
}

auto apply_xor(std::vector<std::byte>& vec_stream,
               std::u16string_view str16_pw) -> void {
  const std::array<std::uint8_t, 16> arr_pad{xor_array_method1(str16_pw)};
  for (const CipherRun& crun_cipher : collect_runs(vec_stream)) {
    std::size_t st_idx{
        (crun_cipher.st_off + crun_cipher.st_len +
         (crun_cipher.b_tail ? std::size_t{4} : std::size_t{0})) %
        16};
    for (std::size_t st_o{crun_cipher.st_off};
         st_o < crun_cipher.st_off + crun_cipher.st_len; ++st_o) {
      const std::uint8_t u1_v{static_cast<std::uint8_t>(
          vec_stream[st_o] ^ static_cast<std::byte>(arr_pad[st_idx]))};
      vec_stream[st_o] = static_cast<std::byte>(ror5(u1_v));
      st_idx = (st_idx + 1) % 16;
    }
  }
}

auto find_file_pass(const std::vector<std::byte>& vec_stream,
                    std::size_t& st_body_off, std::size_t& st_body_len)
    -> bool {
  std::size_t st_pos{0};
  while (st_pos + 4 <= vec_stream.size()) {
    const std::uint16_t u2_id{u2_at(vec_stream, st_pos)};
    const std::uint16_t u2_len{u2_at(vec_stream, st_pos + 2)};
    if (st_pos + 4 + static_cast<std::size_t>(u2_len) > vec_stream.size()) {
      return false;
    }
    if (u2_id == kU2RecFilePass) {
      st_body_off = st_pos + 4;
      st_body_len = u2_len;
      return true;
    }
    if (u2_id == kU2RecEof) {
      return false;
    }
    st_pos = st_pos + 4 + u2_len;
  }
  return false;
}

[[nodiscard]] auto fn_file_pass_info(const std::vector<std::byte>& vec_stream,
                                     std::size_t& st_body_off,
                                     std::size_t& st_body_len)
    -> Result<std::optional<CryptInfo>> {
  if (!find_file_pass(vec_stream, st_body_off, st_body_len)) {
    return std::optional<CryptInfo>{};
  }
  const std::span<const std::byte> sp_body{
      std::span<const std::byte>{vec_stream}.subspan(st_body_off, st_body_len)};
  auto res_info{parse_file_pass(sp_body)};
  if (!res_info) {
    return std::unexpected{res_info.error()};
  }
  return std::optional<CryptInfo>{std::move(*res_info)};
}

auto random_bytes(std::size_t st_len) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out(st_len);
  std::random_device rnd_entropy{};
  for (std::byte& byte_v : vec_out) {
    byte_v = static_cast<std::byte>(rnd_entropy());
  }
  return vec_out;
}

auto copy_to_arr(std::array<std::byte, 16>& arr_dst,
                 std::span<const std::byte> sp_src) -> void {
  std::copy(sp_src.begin(), sp_src.end(), arr_dst.begin());
}

}

auto fn_pw16_units(std::u16string_view str16_pw) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out{};
  vec_out.reserve(str16_pw.size() * 2);
  for (const char16_t ch_unit : str16_pw) {
    vec_out.push_back(static_cast<std::byte>(ch_unit & 0xFF));
    vec_out.push_back(static_cast<std::byte>(ch_unit >> 8));
  }
  return vec_out;
}

auto rc4_block_key(std::span<const std::byte> sp_pw16,
                   std::span<const std::byte> sp_salt, std::uint32_t u4_block)
    -> std::array<std::byte, 16> {
  const std::span<const std::byte> sp_salt16{
      sp_salt.first(std::min<std::size_t>(sp_salt.size(), 16))};
  const std::array<std::byte, 16> arr_h0{
      md5_span(sp_pw16, std::span<const std::byte>{})};
  std::array<std::byte, 16> arr_out{};
  std::ranges::copy(std::span<const std::byte>{arr_h0}.first(5),
                    arr_out.begin());
  std::array<std::byte, 336> arr_buf{};
  const std::span<std::byte> sp_buf{arr_buf};
  const std::span<const std::byte> sp_out{arr_out};
  for (std::size_t st_i{0}; st_i < 16; ++st_i) {
    const std::size_t st_off{st_i * 21};
    std::ranges::copy(sp_out.first(5), sp_buf.subspan(st_off).begin());
    std::ranges::copy(sp_salt16, sp_buf.subspan(st_off + 5).begin());
  }
  const std::array<std::byte, 16> arr_h1{
      md5_span(std::span<const std::byte>{arr_buf.data(), arr_buf.size()},
               std::span<const std::byte>{})};
  std::array<std::byte, 5 + 4> arr_final_in{};
  std::ranges::copy(std::span<const std::byte>{arr_h1}.first(5),
                    arr_final_in.begin());
  arr_final_in[5] = static_cast<std::byte>(u4_block & 0xFF);
  arr_final_in[6] = static_cast<std::byte>((u4_block >> 8) & 0xFF);
  arr_final_in[7] = static_cast<std::byte>((u4_block >> 16) & 0xFF);
  arr_final_in[8] = static_cast<std::byte>((u4_block >> 24) & 0xFF);
  return md5_span(
      std::span<const std::byte>{arr_final_in.data(), arr_final_in.size()},
      std::span<const std::byte>{});
}

auto xor_verify_word(std::u16string_view str16_pw) -> std::uint16_t {
  std::uint16_t u2_verifier{0};
  const auto fn_step{[&](std::uint16_t u2_byte) {
    const std::uint16_t u2_i1{
        static_cast<std::uint16_t>((u2_verifier & 0x4000) != 0 ? 1 : 0)};
    const std::uint16_t u2_i2{static_cast<std::uint16_t>(
        (static_cast<std::uint32_t>(u2_verifier) * 2) & 0x7FFF)};
    u2_verifier = static_cast<std::uint16_t>(u2_i1 ^ u2_i2 ^ u2_byte);
  }};
  for (std::size_t st_i{str16_pw.size()}; st_i-- > 0;) {
    fn_step(static_cast<std::uint16_t>(str16_pw[st_i]));
  }
  fn_step(static_cast<std::uint16_t>(str16_pw.size()));
  return u2_verifier;
}

auto parse_file_pass(std::span<const std::byte> sp_body) -> Result<CryptInfo> {
  CryptInfo crypt_out{};
  if (sp_body.size() < 2) {
    return fail(ErrorCode::kParse, "FILEPASS: record body truncated");
  }
  const std::uint16_t u2_type{u2_at(sp_body, 0)};
  if (u2_type == 0x0000) {
    if (sp_body.size() < 6) {
      return fail(ErrorCode::kParse, "FILEPASS: xor body truncated");
    }
    crypt_out.e_kind = CryptKind::kXor;
    crypt_out.u2_xor_verify = u2_at(sp_body, 4);
    return crypt_out;
  }
  if (u2_type != 0x0001) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "FILEPASS: unsupported encryption type");
  }
  if (sp_body.size() < 6) {
    return fail(ErrorCode::kParse, "FILEPASS: rc4 body truncated");
  }
  const std::uint16_t u2_major{u2_at(sp_body, 2)};
  const std::uint16_t u2_minor{u2_at(sp_body, 4)};
  if (u2_major == 0x0001 && u2_minor == 0x0001) {
    if (sp_body.size() < 54) {
      return fail(ErrorCode::kParse, "FILEPASS: rc4 body truncated");
    }
    crypt_out.e_kind = CryptKind::kRc4;
    copy_to_arr(crypt_out.arr_salt, sp_body.subspan(6, 16));
    copy_to_arr(crypt_out.arr_enc_verifier, sp_body.subspan(22, 16));
    std::copy(sp_body.begin() + 38, sp_body.begin() + 54,
              crypt_out.arr_enc_verifier_hash.begin());
    return crypt_out;
  }
  if ((u2_major == 0x0002 || u2_major == 0x0003 || u2_major == 0x0004) &&
      u2_minor == 0x0002) {
    if (sp_body.size() < 14) {
      return fail(ErrorCode::kParse, "FILEPASS: cryptoapi body truncated");
    }
    const std::uint32_t u4_header_size{u4_at(sp_body, 10)};
    const std::size_t st_header{14};
    if (u4_header_size < 32 ||
        st_header + static_cast<std::size_t>(u4_header_size) + 60 >
            sp_body.size()) {
      return fail(ErrorCode::kParse, "FILEPASS: cryptoapi header truncated");
    }
    const std::span<const std::byte> sp_header{
        sp_body.subspan(st_header, u4_header_size)};
    const std::uint32_t u4_alg{u4_at(sp_header, 8)};
    const std::uint32_t u4_alg_hash{u4_at(sp_header, 12)};
    const std::uint32_t u4_key{u4_at(sp_header, 16)};
    if (u4_alg != 0x00006801 || u4_alg_hash != 0x00008004) {
      return fail(ErrorCode::kUnsupportedEncryption,
                  "FILEPASS: only rc4+sha1 cryptoapi supported");
    }
    std::uint32_t u4_bits{u4_key == 0 ? 40 : u4_key};
    if (u4_bits != 40 && u4_bits != 128) {
      return fail(ErrorCode::kUnsupportedEncryption,
                  "FILEPASS: unsupported cryptoapi key size");
    }
    const std::span<const std::byte> sp_verifier{
        sp_body.subspan(st_header + static_cast<std::size_t>(u4_header_size))};
    crypt_out.e_kind = CryptKind::kRc4CryptoApi;
    crypt_out.u4_key_bits = u4_bits;
    copy_to_arr(crypt_out.arr_salt, sp_verifier.subspan(4, 16));
    copy_to_arr(crypt_out.arr_enc_verifier, sp_verifier.subspan(20, 16));
    std::copy(sp_verifier.begin() + 40, sp_verifier.begin() + 60,
              crypt_out.arr_enc_verifier_hash.begin());
    return crypt_out;
  }
  return fail(ErrorCode::kUnsupportedEncryption,
              "FILEPASS: unsupported encryption version");
}

auto verify_password(const CryptInfo& crypt_source,
                     std::u16string_view str16_pw)
    -> bool {
  switch (crypt_source.e_kind) {
    case CryptKind::kXor:
      return (xor_verify_word(str16_pw) ^ 0xCE4B) == crypt_source.u2_xor_verify;
    case CryptKind::kRc4:
    case CryptKind::kRc4CryptoApi: {
      const std::vector<std::byte> vec_pw{fn_pw16_units(str16_pw)};
      const Rc4Key key_first{fn_rc4_key(crypt_source, vec_pw, 0)};
      Rc4Handle up_rc4{
          rc4_new(std::span<const std::byte>{key_first.arr_bytes}.first(
              key_first.st_len))};
      std::array<std::byte, 16> arr_verifier{};
      std::array<std::byte, 20> arr_hash{};
      for (std::size_t st_i{0}; st_i < 16; ++st_i) {
        arr_verifier[st_i] = crypt_source.arr_enc_verifier[st_i] ^
                             static_cast<std::byte>(rc4_next(*up_rc4));
      }
      for (std::size_t st_i{0}; st_i < 20; ++st_i) {
        arr_hash[st_i] = crypt_source.arr_enc_verifier_hash[st_i] ^
                         static_cast<std::byte>(rc4_next(*up_rc4));
      }
      if (crypt_source.e_kind == CryptKind::kRc4) {
        const std::array<std::byte, 16> arr_md5{
            md5_span(std::span<const std::byte>{arr_verifier},
                     std::span<const std::byte>{})};
        return std::equal(arr_md5.begin(), arr_md5.end(), arr_hash.begin());
      }
      const std::array<std::byte, 20> arr_sha{
          sha1_span(std::span<const std::byte>{arr_verifier},
                    std::span<const std::byte>{})};
      return std::equal(arr_sha.begin(), arr_sha.end(), arr_hash.begin());
    }
    default:
      return false;
  }
}

auto decrypt_workbook_stream(std::vector<std::byte>& vec_stream,
                             std::optional<std::u16string_view> opt_pw)
    -> Result<void> {
  std::size_t st_body_off{0};
  std::size_t st_body_len{0};
  auto res_info{fn_file_pass_info(vec_stream, st_body_off, st_body_len)};
  if (!res_info) {
    return std::unexpected{res_info.error()};
  }
  if (!*res_info) {
    return {};
  }
  const CryptInfo& crypt_source{**res_info};
  if (!opt_pw) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "FILEPASS: encrypted workbook requires password");
  }
  const std::u16string_view str16_pw{*opt_pw};
  if (crypt_source.e_kind == CryptKind::kXor &&
      (str16_pw.empty() || str16_pw.size() > kStXorPwUnitsMax)) {
    return fail(ErrorCode::kInvalid,
                "FILEPASS: xor password length out of range");
  }
  if (str16_pw.size() > kStPwUnitsMax) {
    return fail(ErrorCode::kInvalid, "FILEPASS: password too long");
  }
  if (!verify_password(crypt_source, str16_pw)) {
    return fail(ErrorCode::kWrongPassword, "FILEPASS: wrong password");
  }
  if (crypt_source.e_kind == CryptKind::kXor) {
    apply_xor(vec_stream, str16_pw);
  } else {
    apply_rc4(vec_stream, crypt_source, str16_pw);
  }
  vec_stream[st_body_off - 4] = std::byte{0};
  vec_stream[st_body_off - 3] = std::byte{0};
  std::fill(
      vec_stream.begin() + static_cast<std::ptrdiff_t>(st_body_off),
      vec_stream.begin() + static_cast<std::ptrdiff_t>(st_body_off + st_body_len),
      std::byte{0});
  return {};
}

auto encrypt_workbook_stream(std::vector<std::byte>& vec_stream,
                             std::u16string_view str16_pw) -> Result<void> {
  if (str16_pw.empty() || str16_pw.size() > kStPwUnitsMax) {
    return fail(ErrorCode::kInvalid, "password length out of range");
  }
  std::size_t st_body_off{0};
  std::size_t st_body_len{0};
  auto res_info{fn_file_pass_info(vec_stream, st_body_off, st_body_len)};
  if (!res_info) {
    return std::unexpected{res_info.error()};
  }
  if (!*res_info) {
    return fail(ErrorCode::kInvalid, "FILEPASS record missing before encrypt");
  }
  const CryptInfo& crypt_source{**res_info};
  if (crypt_source.e_kind == CryptKind::kXor) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "FILEPASS: xor save not supported");
  }
  if (!verify_password(crypt_source, str16_pw)) {
    return fail(ErrorCode::kInvalid, "FILEPASS does not match password");
  }
  apply_rc4(vec_stream, crypt_source, str16_pw);
  return {};
}

auto make_file_pass_record(std::u16string_view str16_pw)
    -> Result<std::vector<std::byte>> {
  if (str16_pw.empty() || str16_pw.size() > kStPwUnitsMax) {
    return fail(ErrorCode::kInvalid, "password length out of range");
  }
  const std::vector<std::byte> vec_salt{random_bytes(16)};
  const std::vector<std::byte> vec_verifier{random_bytes(16)};
  const std::array<std::byte, 16> arr_hash{
      md5_span(vec_verifier, std::span<const std::byte>{})};
  CryptInfo crypt_out{};
  crypt_out.e_kind = CryptKind::kRc4;
  std::copy(vec_salt.begin(), vec_salt.end(), crypt_out.arr_salt.begin());
  const std::vector<std::byte> vec_pw{fn_pw16_units(str16_pw)};
  const std::array<std::byte, 16> arr_key{rc4_block_key(vec_pw, vec_salt, 0)};
  Rc4Handle up_rc4{rc4_new(arr_key)};
  for (std::size_t st_i{0}; st_i < 16; ++st_i) {
    crypt_out.arr_enc_verifier[st_i] =
        vec_verifier[st_i] ^ static_cast<std::byte>(rc4_next(*up_rc4));
  }
  for (std::size_t st_i{0}; st_i < 16; ++st_i) {
    crypt_out.arr_enc_verifier_hash[st_i] =
        arr_hash[st_i] ^ static_cast<std::byte>(rc4_next(*up_rc4));
  }
  OutBytes ob_body{};
  u2_put(ob_body, 0x0001);
  u2_put(ob_body, 0x0001);
  u2_put(ob_body, 0x0001);
  bytes_put(ob_body, crypt_out.arr_salt);
  bytes_put(ob_body, crypt_out.arr_enc_verifier);
  bytes_put(
      ob_body,
      std::span<const std::byte>{crypt_out.arr_enc_verifier_hash}.first(16));
  OutBytes ob_out{};
  u2_put(ob_out, kU2RecFilePass);
  u2_put(ob_out, 54);
  bytes_put(ob_out, std::span<const std::byte>{ob_body.vec_bytes});
  return std::move(ob_out.vec_bytes);
}

}
