module cppxls.core;

import std;

namespace cppxls::core {

namespace {

constexpr std::size_t kst_block = 1024;
constexpr std::uint16_t ku2_rec_eof = 0x000A;
constexpr std::uint16_t ku2_rec_file_pass = 0x002F;
constexpr std::uint16_t ku2_rec_interface_hdr = 0x00E1;
constexpr std::uint16_t ku2_rec_rrd_head = 0x0138;
constexpr std::uint16_t ku2_rec_usr_excl = 0x0194;
constexpr std::uint16_t ku2_rec_file_lock = 0x0195;
constexpr std::uint16_t ku2_rec_rrd_info = 0x0196;
constexpr std::uint16_t ku2_rec_boundsheet = 0x0085;
constexpr std::uint16_t ku2_rec_bof = 0x0809;
constexpr std::size_t kst_pw_units_max = 255;
constexpr std::size_t kst_xor_pw_units_max = 15;

constexpr std::array<std::uint8_t, 15> karr_xor_pad{
    0xBB, 0xFF, 0xFF, 0xBA, 0xFF, 0xFF, 0xB9, 0x80, 0x00, 0xBE, 0x0F,
    0x00, 0xBF, 0x0F, 0x00};

constexpr std::array<std::uint16_t, 15> karr_xor_initial{
    0xE1F0, 0x1D0F, 0xCC9C, 0x84C0, 0x110C, 0x0E10, 0xF1CE, 0x313E, 0x1872,
    0xE139, 0xD40F, 0x84F9, 0x280C, 0xA96A, 0x4EC3};

constexpr std::array<std::uint16_t, 105> karr_xor_matrix{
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

struct HashCtxFree {
  bool b_md5{true};

  auto operator()(void* p_ctx) const noexcept -> void {
    if (b_md5) {
      botanc::md5_free(p_ctx);
    } else {
      botanc::sha1_free(p_ctx);
    }
  }
};

struct HashCtx {
  std::unique_ptr<void, HashCtxFree> up{};
};

auto fn_hash_update(HashCtx& ctx, std::span<const std::byte> sp_data)
    -> void {
  if (ctx.up.get_deleter().b_md5) {
    botanc::md5_update(
        ctx.up.get(), reinterpret_cast<const std::uint8_t*>(sp_data.data()),
        sp_data.size());
  } else {
    botanc::sha1_update(
        ctx.up.get(), reinterpret_cast<const std::uint8_t*>(sp_data.data()),
        sp_data.size());
  }
}

[[nodiscard]] auto fn_hash_final16(HashCtx& ctx)
    -> std::array<std::byte, 16> {
  std::array<std::byte, 16> arr_out{};
  botanc::md5_final(ctx.up.get(),
                    reinterpret_cast<std::uint8_t*>(arr_out.data()));
  return arr_out;
}

[[nodiscard]] auto fn_hash_final20(HashCtx& ctx)
    -> std::array<std::byte, 20> {
  std::array<std::byte, 20> arr_out{};
  botanc::sha1_final(ctx.up.get(),
                     reinterpret_cast<std::uint8_t*>(arr_out.data()));
  return arr_out;
}

[[nodiscard]] auto fn_hash_new(bool b_is_md5, std::span<const std::byte> sp_a,
                               std::span<const std::byte> sp_b,
                               std::span<const std::byte> sp_c) -> HashCtx {
  HashCtx ctx;
  ctx.up = {b_is_md5 ? botanc::md5_new() : botanc::sha1_new(),
            HashCtxFree{b_is_md5}};
  for (const std::span<const std::byte> sp_part : {sp_a, sp_b, sp_c}) {
    if (!sp_part.empty()) {
      fn_hash_update(ctx, sp_part);
    }
  }
  return ctx;
}

auto md5_span(std::span<const std::byte> sp_a, std::span<const std::byte> sp_b,
              std::span<const std::byte> sp_c = {})
    -> std::array<std::byte, 16> {
  HashCtx ctx{fn_hash_new(true, sp_a, sp_b, sp_c)};
  return fn_hash_final16(ctx);
}

auto sha1_span(std::span<const std::byte> sp_a, std::span<const std::byte> sp_b)
    -> std::array<std::byte, 20> {
  HashCtx ctx{fn_hash_new(false, sp_a, sp_b, {})};
  return fn_hash_final20(ctx);
}

struct Rc4CtxFree {
  auto operator()(void* p_ctx) const noexcept -> void {
    botanc::rc4_free(p_ctx);
  }
};

struct Rc4Ctx {
  std::unique_ptr<void, Rc4CtxFree> up{};
};

[[nodiscard]] auto fn_rc4_new(std::span<const std::byte> sp_key) -> Rc4Ctx {
  return Rc4Ctx{std::unique_ptr<void, Rc4CtxFree>{
      botanc::rc4_new(reinterpret_cast<const std::uint8_t*>(sp_key.data()),
                      sp_key.size())}};
}

[[nodiscard]] auto fn_rc4_next(Rc4Ctx& rc4) -> std::uint8_t {
  return botanc::rc4_next(rc4.up.get());
}

auto fn_rc4_keystream(Rc4Ctx& rc4, std::span<std::uint8_t> sp_out) -> void {
  botanc::rc4_keystream(rc4.up.get(), sp_out);
}

auto pw16_bytes(std::u16string_view str16_pw) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out;
  vec_out.reserve(str16_pw.size() * 2);
  for (const char16_t ch16 : str16_pw) {
    vec_out.push_back(static_cast<std::byte>(ch16 & 0xFF));
    vec_out.push_back(static_cast<std::byte>(ch16 >> 8));
  }
  return vec_out;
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

struct CipherRun {
  std::size_t st_off{0};
  std::size_t st_len{0};
  bool b_tail{false};
};

auto is_plain_record(std::uint16_t ku2_id) -> bool {
  switch (ku2_id) {
    case ku2_rec_bof:
    case ku2_rec_file_pass:
    case ku2_rec_interface_hdr:
    case ku2_rec_rrd_head:
    case ku2_rec_usr_excl:
    case ku2_rec_file_lock:
    case ku2_rec_rrd_info:
      return true;
    default:
      return false;
  }
}

auto collect_runs(const std::vector<std::byte>& vec_stream)
    -> std::vector<CipherRun> {
  std::vector<CipherRun> vec_runs;
  std::size_t st_pos{0};
  const std::size_t kst_size{vec_stream.size()};
  while (st_pos + 4 <= kst_size) {
    const std::uint16_t ku2_id{u2_at(vec_stream, st_pos)};
    const std::uint16_t ku2_len{u2_at(vec_stream, st_pos + 2)};
    const std::size_t kst_body{st_pos + 4};
    if (kst_body + ku2_len > kst_size) {
      break;
    }
    if (is_plain_record(ku2_id)) {
      st_pos = kst_body + ku2_len;
      continue;
    }
    if (ku2_id == ku2_rec_boundsheet && ku2_len >= 4) {
      vec_runs.push_back(
          CipherRun{kst_body + 4, static_cast<std::size_t>(ku2_len) - 4,
                    true});
    } else {
      vec_runs.push_back(CipherRun{kst_body, ku2_len, false});
    }
    st_pos = kst_body + ku2_len;
  }
  return vec_runs;
}

auto apply_rc4(std::vector<std::byte>& vec_stream, const CryptInfo& info,
               std::u16string_view str16_pw) -> void {
  const std::vector<std::byte> vec_pw{pw16_bytes(str16_pw)};
  std::vector<std::uint8_t> vec_mask(vec_stream.size(), 0);
  for (const CipherRun& run : collect_runs(vec_stream)) {
    std::fill(vec_mask.begin() + static_cast<std::ptrdiff_t>(run.st_off),
              vec_mask.begin() + static_cast<std::ptrdiff_t>(run.st_off +
                                                             run.st_len),
              1);
  }
  const std::size_t kst_size{vec_stream.size()};
  for (std::size_t st_block{0}; st_block * kst_block < kst_size; ++st_block) {
    std::array<std::byte, 20> arr_key{};
    std::size_t st_key_len{0};
    if (info.e_kind == CryptKind::eRc4) {
      const std::array<std::byte, 16> karr_key16{rc4_block_key(
          vec_pw, info.arr_salt, static_cast<std::uint32_t>(st_block))};
      std::copy(karr_key16.begin(), karr_key16.end(), arr_key.begin());
      st_key_len = 16;
    } else {
      arr_key = capi_block_key(vec_pw, info.arr_salt,
                               static_cast<std::uint32_t>(st_block));
      st_key_len = info.u4_key_bits / 8;
      if (info.u4_key_bits == 40) {
        st_key_len = 16;
        std::ranges::fill(std::span<std::byte>{arr_key}.subspan(5),
                          std::byte{0});
      }
    }
    const std::size_t kst_end{
        std::min((st_block + 1) * kst_block, kst_size)};
    const std::size_t kst_take{kst_end - st_block * kst_block};
    std::array<std::uint8_t, kst_block> arr_ks{};
    Rc4Ctx rc4{fn_rc4_new(
        std::span<const std::byte>{arr_key}.first(st_key_len))};
    fn_rc4_keystream(rc4, std::span<std::uint8_t>{arr_ks}.first(kst_take));
    for (std::size_t st_o{st_block * kst_block}; st_o < kst_end; ++st_o) {
      if (vec_mask[st_o] != 0) {
        vec_stream[st_o] =
            vec_stream[st_o] ^
            static_cast<std::byte>(arr_ks[st_o - st_block * kst_block]);
      }
    }
  }
}

auto ror5(std::uint8_t u1_v) -> std::uint8_t {
  return static_cast<std::uint8_t>((u1_v >> 5) | (u1_v << 3));
}

auto xor_key_method1(std::u16string_view str16_pw) -> std::uint16_t {
  const std::size_t st_len{str16_pw.empty() ? 1 : str16_pw.size()};
  std::uint16_t u2_key{karr_xor_initial.at(st_len - 1)};
  std::size_t st_elem{0x68};
  for (std::size_t st_c{str16_pw.size()}; st_c-- > 0;) {
    std::uint32_t u4_ch{str16_pw[st_c]};
    for (int i{0}; i < 7; ++i) {
      if ((u4_ch & 0x40) != 0) {
        u2_key = static_cast<std::uint16_t>(
            u2_key ^ karr_xor_matrix.at(st_elem));
      }
      u4_ch = (u4_ch << 1) & 0xFF;
      st_elem -= 1;
    }
  }
  return u2_key;
}

auto xor_array_method1(std::u16string_view str16_pw)
    -> std::array<std::uint8_t, 16> {
  const std::uint16_t ku2_key{xor_key_method1(str16_pw)};
  const std::uint8_t ku1_key_hi{static_cast<std::uint8_t>(ku2_key >> 8)};
  const std::uint8_t ku1_key_lo{static_cast<std::uint8_t>(ku2_key & 0xFF)};
  std::array<std::uint8_t, 16> arr_out{};
  std::size_t st_index{str16_pw.size()};
  const auto fn_ror{[](std::uint32_t u4_a, std::uint8_t u1_b) -> std::uint8_t {
    const std::uint32_t ku4_x{u4_a ^ u1_b};
    return static_cast<std::uint8_t>(((ku4_x >> 1) | (ku4_x << 7)) & 0xFF);
  }};
  if (st_index % 2 == 1) {
    arr_out[st_index] = fn_ror(karr_xor_pad[0], ku1_key_hi);
    st_index -= 1;
    arr_out[st_index] = fn_ror(str16_pw[st_index], ku1_key_lo);
  }
  while (st_index > 0) {
    st_index -= 1;
    arr_out[st_index] = fn_ror(str16_pw[st_index], ku1_key_hi);
    st_index -= 1;
    arr_out[st_index] = fn_ror(str16_pw[st_index], ku1_key_lo);
  }
  std::size_t st_pad{15 - str16_pw.size()};
  std::size_t st_out{15};
  while (st_pad > 0) {
    arr_out[st_out] = fn_ror(karr_xor_pad[st_pad], ku1_key_hi);
    st_out -= 1;
    st_pad -= 1;
    arr_out[st_out] = fn_ror(karr_xor_pad[st_pad], ku1_key_lo);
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
  const std::array<std::uint8_t, 16> karr_pad{xor_array_method1(str16_pw)};
  for (const CipherRun& run : collect_runs(vec_stream)) {
    std::size_t st_idx{(run.st_off + run.st_len +
                        (run.b_tail ? std::size_t{4} : std::size_t{0})) %
                       16};
    for (std::size_t st_o{run.st_off}; st_o < run.st_off + run.st_len; ++st_o) {
      const std::uint8_t ku1_v{static_cast<std::uint8_t>(
          vec_stream[st_o] ^ static_cast<std::byte>(karr_pad[st_idx]))};
      vec_stream[st_o] = static_cast<std::byte>(ror5(ku1_v));
      st_idx = (st_idx + 1) % 16;
    }
  }
}

auto find_file_pass(const std::vector<std::byte>& vec_stream,
                    std::size_t& st_body_off, std::size_t& st_body_len)
    -> bool {
  std::size_t st_pos{0};
  while (st_pos + 4 <= vec_stream.size()) {
    const std::uint16_t ku2_id{u2_at(vec_stream, st_pos)};
    const std::uint16_t ku2_len{u2_at(vec_stream, st_pos + 2)};
    if (st_pos + 4 + static_cast<std::size_t>(ku2_len) > vec_stream.size()) {
      return false;
    }
    if (ku2_id == ku2_rec_file_pass) {
      st_body_off = st_pos + 4;
      st_body_len = ku2_len;
      return true;
    }
    if (ku2_id == ku2_rec_eof) {
      return false;
    }
    st_pos = st_pos + 4 + ku2_len;
  }
  return false;
}

auto random_bytes(std::size_t st_len) -> std::vector<std::byte> {
  std::vector<std::byte> vec_out(st_len);
  std::random_device rnd;
  for (std::byte& byte_v : vec_out) {
    byte_v = static_cast<std::byte>(rnd());
  }
  return vec_out;
}

auto copy_to_arr(std::array<std::byte, 16>& arr_dst,
                 std::span<const std::byte> sp_src) -> void {
  std::copy(sp_src.begin(), sp_src.end(), arr_dst.begin());
}

}

auto rc4_block_key(std::span<const std::byte> sp_pw16,
                   std::span<const std::byte> sp_salt, std::uint32_t u4_block)
    -> std::array<std::byte, 16> {
  const std::span<const std::byte> ksp_salt{
      sp_salt.first(std::min<std::size_t>(sp_salt.size(), 16))};
  const std::array<std::byte, 16> karr_h0{
      md5_span(sp_pw16, std::span<const std::byte>{})};
  std::array<std::byte, 16> karr_out{};
  std::ranges::copy(std::span<const std::byte>{karr_h0}.first(5),
                    karr_out.begin());
  std::array<std::byte, 336> karr_buf{};
  const std::span<std::byte> sp_buf{karr_buf};
  const std::span<const std::byte> ksp_out{karr_out};
  for (std::size_t st_i{0}; st_i < 16; ++st_i) {
    const std::size_t kst_off{st_i * 21};
    std::ranges::copy(ksp_out.first(5), sp_buf.subspan(kst_off).begin());
    std::ranges::copy(ksp_salt, sp_buf.subspan(kst_off + 5).begin());
  }
  const std::array<std::byte, 16> karr_h1{
      md5_span(std::span<const std::byte>{karr_buf.data(), karr_buf.size()},
               std::span<const std::byte>{})};
  std::array<std::byte, 5 + 4> karr_final_in{};
  std::ranges::copy(std::span<const std::byte>{karr_h1}.first(5),
                    karr_final_in.begin());
  karr_final_in[5] = static_cast<std::byte>(u4_block & 0xFF);
  karr_final_in[6] = static_cast<std::byte>((u4_block >> 8) & 0xFF);
  karr_final_in[7] = static_cast<std::byte>((u4_block >> 16) & 0xFF);
  karr_final_in[8] = static_cast<std::byte>((u4_block >> 24) & 0xFF);
  return md5_span(
      std::span<const std::byte>{karr_final_in.data(), karr_final_in.size()},
      std::span<const std::byte>{});
}

auto xor_verify_word(std::u16string_view str16_pw) -> std::uint16_t {
  std::uint16_t u2_verifier{0};
  const auto fn_step{[&](std::uint16_t u2_byte) {
    const std::uint16_t ku2_i1{static_cast<std::uint16_t>(
        (u2_verifier & 0x4000) != 0 ? 1 : 0)};
    const std::uint16_t ku2_i2{static_cast<std::uint16_t>(
        (static_cast<std::uint32_t>(u2_verifier) * 2) & 0x7FFF)};
    u2_verifier = static_cast<std::uint16_t>(ku2_i1 ^ ku2_i2 ^ u2_byte);
  }};
  for (std::size_t st_i{str16_pw.size()}; st_i-- > 0;) {
    fn_step(static_cast<std::uint16_t>(str16_pw[st_i]));
  }
  fn_step(static_cast<std::uint16_t>(str16_pw.size()));
  return u2_verifier;
}

auto parse_file_pass(std::span<const std::byte> sp_body) -> Result<CryptInfo> {
  CryptInfo info;
  if (sp_body.size() < 2) {
    return fail(ErrorCode::kParse, "FILEPASS: record body truncated");
  }
  const std::uint16_t ku2_type{u2_at(sp_body, 0)};
  if (ku2_type == 0x0000) {
    if (sp_body.size() < 6) {
      return fail(ErrorCode::kParse, "FILEPASS: xor body truncated");
    }
    info.e_kind = CryptKind::eXor;
    info.u2_xor_verify = u2_at(sp_body, 4);
    return info;
  }
  if (ku2_type != 0x0001) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "FILEPASS: unsupported encryption type");
  }
  if (sp_body.size() < 6) {
    return fail(ErrorCode::kParse, "FILEPASS: rc4 body truncated");
  }
  const std::uint16_t ku2_major{u2_at(sp_body, 2)};
  const std::uint16_t ku2_minor{u2_at(sp_body, 4)};
  if (ku2_major == 0x0001 && ku2_minor == 0x0001) {
    if (sp_body.size() < 54) {
      return fail(ErrorCode::kParse, "FILEPASS: rc4 body truncated");
    }
    info.e_kind = CryptKind::eRc4;
    copy_to_arr(info.arr_salt, sp_body.subspan(6, 16));
    copy_to_arr(info.arr_enc_verifier, sp_body.subspan(22, 16));
    std::copy(sp_body.begin() + 38, sp_body.begin() + 54,
              info.arr_enc_verifier_hash.begin());
    return info;
  }
  if ((ku2_major == 0x0002 || ku2_major == 0x0003 || ku2_major == 0x0004) &&
      ku2_minor == 0x0002) {
    if (sp_body.size() < 14) {
      return fail(ErrorCode::kParse, "FILEPASS: cryptoapi body truncated");
    }
    const std::uint32_t ku4_header_size{u4_at(sp_body, 10)};
    const std::size_t kst_header{14};
    if (ku4_header_size < 32 ||
        kst_header + static_cast<std::size_t>(ku4_header_size) + 60 >
            sp_body.size()) {
      return fail(ErrorCode::kParse, "FILEPASS: cryptoapi header truncated");
    }
    const std::span<const std::byte> sp_header{
        sp_body.subspan(kst_header, ku4_header_size)};
    const std::uint32_t ku4_alg{u4_at(sp_header, 8)};
    const std::uint32_t ku4_alg_hash{u4_at(sp_header, 12)};
    const std::uint32_t ku4_key{u4_at(sp_header, 16)};
    if (ku4_alg != 0x00006801 || ku4_alg_hash != 0x00008004) {
      return fail(ErrorCode::kUnsupportedEncryption,
                  "FILEPASS: only rc4+sha1 cryptoapi supported");
    }
    std::uint32_t u4_bits{ku4_key == 0 ? 40 : ku4_key};
    if (u4_bits != 40 && u4_bits != 128) {
      return fail(ErrorCode::kUnsupportedEncryption,
                  "FILEPASS: unsupported cryptoapi key size");
    }
    const std::span<const std::byte> sp_verifier{
        sp_body.subspan(kst_header + static_cast<std::size_t>(ku4_header_size))};
    info.e_kind = CryptKind::eRc4CryptoApi;
    info.u4_key_bits = u4_bits;
    copy_to_arr(info.arr_salt, sp_verifier.subspan(4, 16));
    copy_to_arr(info.arr_enc_verifier, sp_verifier.subspan(20, 16));
    std::copy(sp_verifier.begin() + 40, sp_verifier.begin() + 60,
              info.arr_enc_verifier_hash.begin());
    return info;
  }
  return fail(ErrorCode::kUnsupportedEncryption,
              "FILEPASS: unsupported encryption version");
}

auto verify_password(const CryptInfo& info, std::u16string_view str16_pw)
    -> bool {
  switch (info.e_kind) {
    case CryptKind::eXor:
      return (xor_verify_word(str16_pw) ^ 0xCE4B) == info.u2_xor_verify;
    case CryptKind::eRc4:
    case CryptKind::eRc4CryptoApi: {
      const std::vector<std::byte> vec_pw{pw16_bytes(str16_pw)};
      std::array<std::byte, 20> arr_key{};
      std::size_t st_key_len{0};
      if (info.e_kind == CryptKind::eRc4) {
        const std::array<std::byte, 16> karr_key16{
            rc4_block_key(vec_pw, info.arr_salt, 0)};
        std::copy(karr_key16.begin(), karr_key16.end(), arr_key.begin());
        st_key_len = 16;
      } else {
        arr_key = capi_block_key(vec_pw, info.arr_salt, 0);
        st_key_len = info.u4_key_bits / 8;
        if (info.u4_key_bits == 40) {
          st_key_len = 16;
          std::ranges::fill(std::span<std::byte>{arr_key}.subspan(5),
                            std::byte{0});
        }
      }
      Rc4Ctx rc4{fn_rc4_new(
          std::span<const std::byte>{arr_key}.first(st_key_len))};
      std::array<std::byte, 16> arr_verifier{};
      std::array<std::byte, 20> arr_hash{};
      for (std::size_t st_i{0}; st_i < 16; ++st_i) {
        arr_verifier[st_i] =
            info.arr_enc_verifier[st_i] ^
            static_cast<std::byte>(fn_rc4_next(rc4));
      }
      for (std::size_t st_i{0}; st_i < 20; ++st_i) {
        arr_hash[st_i] = info.arr_enc_verifier_hash[st_i] ^
                         static_cast<std::byte>(fn_rc4_next(rc4));
      }
      if (info.e_kind == CryptKind::eRc4) {
        const std::array<std::byte, 16> karr_md5{md5_span(
            std::span<const std::byte>{arr_verifier},
            std::span<const std::byte>{})};
        return std::equal(karr_md5.begin(), karr_md5.end(), arr_hash.begin());
      }
      const std::array<std::byte, 20> karr_sha{sha1_span(
          std::span<const std::byte>{arr_verifier},
          std::span<const std::byte>{})};
      return std::equal(karr_sha.begin(), karr_sha.end(), arr_hash.begin());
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
  if (!find_file_pass(vec_stream, st_body_off, st_body_len)) {
    return {};
  }
  const std::span<const std::byte> ksp_body{
      std::span<const std::byte>{vec_stream}.subspan(st_body_off, st_body_len)};
  auto res_info{parse_file_pass(ksp_body)};
  if (!res_info) {
    return std::unexpected{res_info.error()};
  }
  const CryptInfo& info{*res_info};
  if (!opt_pw) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "FILEPASS: encrypted workbook requires password");
  }
  const std::u16string_view kstr16_pw{*opt_pw};
  if (info.e_kind == CryptKind::eXor &&
      (kstr16_pw.empty() || kstr16_pw.size() > kst_xor_pw_units_max)) {
    return fail(ErrorCode::kInvalid,
                "FILEPASS: xor password length out of range");
  }
  if (kstr16_pw.size() > kst_pw_units_max) {
    return fail(ErrorCode::kInvalid, "FILEPASS: password too long");
  }
  if (!verify_password(info, kstr16_pw)) {
    return fail(ErrorCode::kWrongPassword, "FILEPASS: wrong password");
  }
  if (info.e_kind == CryptKind::eXor) {
    apply_xor(vec_stream, kstr16_pw);
  } else {
    apply_rc4(vec_stream, info, kstr16_pw);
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
  if (str16_pw.empty() || str16_pw.size() > kst_pw_units_max) {
    return fail(ErrorCode::kInvalid, "password length out of range");
  }
  std::size_t st_body_off{0};
  std::size_t st_body_len{0};
  if (!find_file_pass(vec_stream, st_body_off, st_body_len)) {
    return fail(ErrorCode::kInvalid, "FILEPASS record missing before encrypt");
  }
  const std::span<const std::byte> ksp_body{
      std::span<const std::byte>{vec_stream}.subspan(st_body_off, st_body_len)};
  auto res_info{parse_file_pass(ksp_body)};
  if (!res_info) {
    return std::unexpected{res_info.error()};
  }
  if (res_info->e_kind == CryptKind::eXor) {
    return fail(ErrorCode::kUnsupportedEncryption,
                "FILEPASS: xor save not supported");
  }
  if (!verify_password(*res_info, str16_pw)) {
    return fail(ErrorCode::kInvalid, "FILEPASS does not match password");
  }
  apply_rc4(vec_stream, *res_info, str16_pw);
  return {};
}

auto make_file_pass_record(std::u16string_view str16_pw)
    -> Result<std::vector<std::byte>> {
  if (str16_pw.empty() || str16_pw.size() > kst_pw_units_max) {
    return fail(ErrorCode::kInvalid, "password length out of range");
  }
  const std::vector<std::byte> vec_salt{random_bytes(16)};
  const std::vector<std::byte> vec_verifier{random_bytes(16)};
  const std::array<std::byte, 16> karr_hash{
      md5_span(vec_verifier, std::span<const std::byte>{})};
  CryptInfo info;
  info.e_kind = CryptKind::eRc4;
  std::copy(vec_salt.begin(), vec_salt.end(), info.arr_salt.begin());
  const std::vector<std::byte> vec_pw{pw16_bytes(str16_pw)};
  const std::array<std::byte, 16> karr_key{rc4_block_key(vec_pw, vec_salt, 0)};
  Rc4Ctx rc4{fn_rc4_new(
      std::span<const std::byte>{karr_key.data(), karr_key.size()})};
  for (std::size_t st_i{0}; st_i < 16; ++st_i) {
    info.arr_enc_verifier[st_i] =
        vec_verifier[st_i] ^ static_cast<std::byte>(fn_rc4_next(rc4));
  }
  for (std::size_t st_i{0}; st_i < 16; ++st_i) {
    info.arr_enc_verifier_hash[st_i] =
        karr_hash[st_i] ^ static_cast<std::byte>(fn_rc4_next(rc4));
  }
  OutBytes body;
  u2_put(body, 0x0001);
  u2_put(body, 0x0001);
  u2_put(body, 0x0001);
  bytes_put(body, info.arr_salt);
  bytes_put(body, info.arr_enc_verifier);
  bytes_put(
      body, std::span<const std::byte>{info.arr_enc_verifier_hash}.first(16));
  OutBytes out;
  u2_put(out, ku2_rec_file_pass);
  u2_put(out, 54);
  bytes_put(out, std::span<const std::byte>{body.vec});
  return std::move(out.vec);
}

}
