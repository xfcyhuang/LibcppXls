import std;
import cppxls.core;
import cppxls.xls;
import cppxls.test.fixture;
import cppxls.test.corpus;

#include "unit_cases.hpp"

namespace cppxls::test::unit {

namespace {

auto crypt_fixture() -> cppxls::xls::WriteWorkbook {
  cppxls::xls::WriteWorkbook wwb_out{};
  cppxls::xls::WriteSheet sheet_out{};
  sheet_out.str_name = "Data";
  sheet_out.vec_cells = {
      cppxls::xls::WriteCell{
          .u4_row = 0, .u4_col = 0,
          .opt_str = std::string{"\xE4\xB8\xAD\xE6\x96\x87\xF0\x9F\x98\x80"}},
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 1, .fp8_value = 1.5},
      cppxls::xls::WriteCell{.u4_row = 1, .u4_col = 0,
                                .opt_formula = std::string{"=B1*4"},
                                .fp8_value = 6.0},
  };
  sheet_out.vec_merges = {cppxls::core::MergeRange{0, 1, 0, 1}};
  wwb_out.vec_sheets.push_back(std::move(sheet_out));
  cppxls::xls::WriteSheet sheet_big{};
  sheet_big.str_name = "Big";
  std::string str_pad{"pad"};
  for (std::size_t st_i{0}; st_i < 10; ++st_i) {
    str_pad += "0123456789ABCDEFG";
  }
  for (std::uint16_t u2_r{0}; u2_r < 40; ++u2_r) {
    sheet_big.vec_cells.push_back(
        cppxls::xls::WriteCell{.u4_row = u2_r, .u4_col = 0,
                               .opt_str = str_pad +
                                          cppxls::test::corpus_u32_text(u2_r)});
    sheet_big.vec_cells.push_back(
        cppxls::xls::WriteCell{.u4_row = u2_r, .u4_col = 1,
                                  .fp8_value = static_cast<double>(u2_r)});
  }
  wwb_out.vec_sheets.push_back(std::move(sheet_big));
  return wwb_out;
}

auto crypt_dump_cells(const cppxls::core::Workbook& wb_source) -> std::string {
  std::string str_out{};
  for (std::size_t st_s{0}; st_s < wb_source.vec_sheets.size(); ++st_s) {
    auto res_ws{cppxls::xls::parse_worksheet(wb_source, st_s)};
    if (!res_ws) {
      return "parse failed";
    }
    str_out += wb_source.vec_sheets[st_s].str_name + ";";
    str_out += std::format("{}x{};", res_ws->vec_rows.size(),
                           cppxls::core::worksheet_col_count(*res_ws));
    str_out += std::format("merges{};", res_ws->vec_merges.size());
    for (const cppxls::core::RowData& row_cur : res_ws->vec_rows) {
      for (const cppxls::core::Cell& cell_cur : row_cur.vec_cells) {
        const cppxls::core::CellText ctext_value{
            cppxls::core::cell_text(wb_source, cell_cur)};
        str_out += std::format("{}:{}:{},", cell_cur.u4_row, cell_cur.u4_col,
                               ctext_value.str_value);
        if (cell_cur.opt_formula) {
          str_out += *cell_cur.opt_formula + ",";
        }
      }
    }
    str_out += "\n";
  }
  return str_out;
}

}

auto case_crypt_vectors() -> int {
  using cppxls::core::CryptInfo;
  using cppxls::core::CryptKind;
  const std::u16string str16_pw{u"password1"};
  std::vector<std::byte> vec_pw{};
  for (const char16_t ch_in : str16_pw) {
    vec_pw.push_back(static_cast<std::byte>(ch_in & 0xFF));
    vec_pw.push_back(static_cast<std::byte>(ch_in >> 8));
  }
  const std::array<std::byte, 16> arr_salt{
      std::byte{0xE8}, std::byte{0x77}, std::byte{0x2C}, std::byte{0x1D},
      std::byte{0x91}, std::byte{0xC5}, std::byte{0x6A}, std::byte{0x37},
      std::byte{0x96}, std::byte{0x47}, std::byte{0x61}, std::byte{0xB2},
      std::byte{0x80}, std::byte{0x18}, std::byte{0x32}, std::byte{0x17}};
  const std::array<std::byte, 16> arr_key{
      std::byte{0x20}, std::byte{0xBF}, std::byte{0x32}, std::byte{0xDD},
      std::byte{0xF5}, std::byte{0x40}, std::byte{0x85}, std::byte{0x8C},
      std::byte{0x51}, std::byte{0x37}, std::byte{0x44}, std::byte{0xAF},
      std::byte{0x0F}, std::byte{0x24}, std::byte{0xE0}, std::byte{0x3C}};
  const std::array<std::byte, 16> arr_key0{
      cppxls::core::rc4_block_key(vec_pw, arr_salt, 0)};
  if (arr_key0 != arr_key) {
    std::println("rc4 block key mismatch");
    return 1;
  }
  CryptInfo crypt_info{};
  crypt_info.e_kind = CryptKind::eRc4;
  crypt_info.arr_salt = arr_salt;
  const std::array<std::byte, 16> arr_ev{
      std::byte{0xC9}, std::byte{0xE9}, std::byte{0x97}, std::byte{0xD4},
      std::byte{0x54}, std::byte{0x97}, std::byte{0x3D}, std::byte{0x31},
      std::byte{0x0B}, std::byte{0xB1}, std::byte{0xBA}, std::byte{0x70},
      std::byte{0x14}, std::byte{0x26}, std::byte{0x83}, std::byte{0x7E}};
  const std::array<std::byte, 16> arr_eh{
      std::byte{0xB1}, std::byte{0xDE}, std::byte{0x17}, std::byte{0x8F},
      std::byte{0x07}, std::byte{0xE9}, std::byte{0x89}, std::byte{0xC4},
      std::byte{0x4D}, std::byte{0xAE}, std::byte{0x5E}, std::byte{0x4C},
      std::byte{0xF9}, std::byte{0x6A}, std::byte{0xC4}, std::byte{0x07}};
  crypt_info.arr_enc_verifier = arr_ev;
  std::copy(arr_eh.begin(), arr_eh.end(),
            crypt_info.arr_enc_verifier_hash.begin());
  if (!cppxls::core::verify_password(crypt_info, str16_pw)) {
    std::println("rc4 verifier rejected correct password");
    return 1;
  }
  if (cppxls::core::verify_password(crypt_info, u"password2")) {
    std::println("rc4 verifier accepted wrong password");
    return 1;
  }
  if ((cppxls::core::xor_verify_word(u"VelvetSweatshop") ^ 0xCE4B) !=
      0x9A0A) {
    std::println("xor verify word mismatch");
    return 1;
  }
  const auto res_rec{cppxls::core::make_file_pass_record(u"secret")};
  if (!res_rec) {
    std::println("make_file_pass_record failed: {}",
                 res_rec.error().str_message);
    return 1;
  }
  const std::span<const std::byte> sp_body{
      std::span<const std::byte>{*res_rec}.subspan(4)};
  auto res_info{cppxls::core::parse_file_pass(sp_body)};
  if (!res_info) {
    std::println("parse_file_pass failed: {}", res_info.error().str_message);
    return 1;
  }
  if (!cppxls::core::verify_password(*res_info, u"secret")) {
    std::println("generated filepass rejected own password");
    return 1;
  }
  if (cppxls::core::verify_password(*res_info, u"Secret")) {
    std::println("generated filepass accepted wrong password");
    return 1;
  }
  return 0;
}

auto case_crypt_roundtrip() -> int {
  const cppxls::xls::WriteWorkbook wwb_source{crypt_fixture()};
  const char ch_pw[]{"pw \xE6\xB5\x8B\xE8\xAF\x95"};
  auto res_plain{cppxls::xls::write_workbook_bytes(wwb_source)};
  if (!res_plain) {
    std::println("plain write failed: {}", res_plain.error().str_message);
    return 1;
  }
  const auto res_wb_plain{
      cppxls::xls::open_workbook_buffer(*res_plain)};
  if (!res_wb_plain) {
    std::println("plain open failed");
    return 1;
  }
  const std::string str_plain{crypt_dump_cells(*res_wb_plain)};
  for (const cppxls::xls::SaveMode e_mode :
       {cppxls::xls::SaveMode::eFull, cppxls::xls::SaveMode::eFastWrite}) {
    auto res_enc{cppxls::xls::write_workbook_bytes(wwb_source, e_mode, ch_pw)};
    if (!res_enc) {
      std::println("encrypted write failed: {}",
                   res_enc.error().str_message);
      return 1;
    }
    if (*res_enc == *res_plain) {
      std::println("encrypted bytes identical to plain");
      return 1;
    }
    for (const cppxls::core::OpenMode e_open :
         {cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead}) {
      const auto res_wb{
          cppxls::xls::open_workbook_buffer(*res_enc, e_open, ch_pw)};
      if (!res_wb) {
        std::println("encrypted open failed: {}",
                     res_wb.error().str_message);
        return 1;
      }
      if (e_open == cppxls::core::OpenMode::eFull &&
          crypt_dump_cells(*res_wb) != str_plain) {
        std::println("encrypted roundtrip cells differ (save mode {})",
                     e_mode == cppxls::xls::SaveMode::eFull ? 0 : 1);
        return 1;
      }
    }
  }
  const auto res_owned{
      cppxls::xls::open_workbook_owned(
          *res_plain, cppxls::core::OpenMode::eFull, ch_pw)};
  if (!res_owned) {
    std::println("password on unencrypted buffer failed");
    return 1;
  }
  return 0;
}

auto case_crypt_errors() -> int {
  const cppxls::xls::WriteWorkbook wwb_source{crypt_fixture()};
  auto res_enc{cppxls::xls::write_workbook_bytes(wwb_source, "secret")};
  if (!res_enc) {
    std::println("encrypted write failed: {}", res_enc.error().str_message);
    return 1;
  }
  const auto res_no_pw{cppxls::xls::open_workbook_buffer(*res_enc)};
  if (res_no_pw || res_no_pw.error().e_code !=
                       cppxls::core::ErrorCode::kUnsupportedEncryption) {
    std::println("missing password not rejected");
    return 1;
  }
  const auto res_bad_pw{
      cppxls::xls::open_workbook_buffer(*res_enc, cppxls::core::OpenMode::eFull,
                                        "wrong")};
  if (res_bad_pw ||
      res_bad_pw.error().e_code != cppxls::core::ErrorCode::kWrongPassword) {
    std::println("wrong password not rejected");
    return 1;
  }
  auto res_empty_pw{cppxls::xls::write_workbook_bytes(wwb_source, "")};
  if (res_empty_pw ||
      res_empty_pw.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("empty write password not rejected (ok={} code={})",
                 res_empty_pw.has_value(),
                 res_empty_pw.has_value()
                     ? std::string{"?"}
                     : std::string{cppxls::core::error_text(
                           res_empty_pw.error().e_code)});
    return 1;
  }
  const std::string str_long(256, 'x');
  auto res_long_pw{cppxls::xls::write_workbook_bytes(wwb_source, str_long)};
  if (res_long_pw ||
      res_long_pw.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("overlong write password not rejected");
    return 1;
  }
  auto res_short_pw{
      cppxls::xls::write_workbook_bytes(wwb_source, std::string(255, 'x'))};
  if (!res_short_pw) {
    std::println("255-char password rejected: {}",
                 res_short_pw.error().str_message);
    return 1;
  }
  ByteBuilder bb_xor_stream{};
  fn_bb_u2(bb_xor_stream, kU2RecBof);
  fn_bb_u2(bb_xor_stream, 4);
  fn_bb_u2(bb_xor_stream, kU2Biff8);
  fn_bb_u2(bb_xor_stream, kU2SubGlobals);
  fn_bb_u2(bb_xor_stream, kU2RecFilePass);
  fn_bb_u2(bb_xor_stream, 6);
  fn_bb_u2(bb_xor_stream, 0x0000);
  fn_bb_u2(bb_xor_stream, 0x0000);
  fn_bb_u2(bb_xor_stream, 0xCE4B);
  fn_bb_u2(bb_xor_stream, kU2RecNumber);
  fn_bb_u2(bb_xor_stream, 14);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_f8(bb_xor_stream, 1.0);
  fn_bb_u2(bb_xor_stream, kU2RecEof);
  fn_bb_u2(bb_xor_stream, 0);
  std::vector<std::byte> vec_xor{bb_xor_stream.vec_bytes};
  const auto res_xor_empty{cppxls::core::decrypt_workbook_stream(
      vec_xor, std::optional<std::u16string_view>{std::u16string_view{}})};
  if (res_xor_empty ||
      res_xor_empty.error().e_code != cppxls::core::ErrorCode::kInvalid) {
    std::println("empty xor password not rejected as invalid (ok={})",
                 res_xor_empty.has_value());
    return 1;
  }
  const auto res_xor_save{cppxls::core::encrypt_workbook_stream(
      vec_xor, u"pw")};
  if (res_xor_save ||
      res_xor_save.error().e_code !=
          cppxls::core::ErrorCode::kUnsupportedEncryption) {
    std::println("xor save not rejected (ok={})", res_xor_save.has_value());
    return 1;
  }
  return 0;
}

auto case_xor_even_password() -> int {
  const std::u16string str16_pw{u"pw"};
  ByteBuilder bb_xor_stream{};
  fn_bb_u2(bb_xor_stream, kU2RecBof);
  fn_bb_u2(bb_xor_stream, 4);
  fn_bb_u2(bb_xor_stream, kU2Biff8);
  fn_bb_u2(bb_xor_stream, kU2SubGlobals);
  const std::uint16_t u2_verify{static_cast<std::uint16_t>(
      cppxls::core::xor_verify_word(str16_pw) ^ 0xCE4B)};
  fn_bb_u2(bb_xor_stream, kU2RecFilePass);
  fn_bb_u2(bb_xor_stream, 6);
  fn_bb_u2(bb_xor_stream, 0x0000);
  fn_bb_u2(bb_xor_stream, 0x0000);
  fn_bb_u2(bb_xor_stream, u2_verify);
  fn_bb_u2(bb_xor_stream, kU2RecNumber);
  fn_bb_u2(bb_xor_stream, 14);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_f8(bb_xor_stream, 1.0);
  fn_bb_u2(bb_xor_stream, kU2RecEof);
  fn_bb_u2(bb_xor_stream, 0);
  std::vector<std::byte> vec_xor{bb_xor_stream.vec_bytes};
  const auto res_dec{cppxls::core::decrypt_workbook_stream(
      vec_xor,
      std::optional<std::u16string_view>{std::u16string_view{str16_pw}})};
  if (!res_dec) {
    std::println("even xor password rejected: {}",
                 res_dec.error().str_message);
    return 1;
  }
  return 0;
}

auto case_rc4_salt_clamp() -> int {
  std::vector<std::byte> vec_pw{};
  for (const char16_t ch_in : std::u16string{u"salt"}) {
    vec_pw.push_back(static_cast<std::byte>(ch_in & 0xFF));
    vec_pw.push_back(static_cast<std::byte>(ch_in >> 8));
  }
  std::vector<std::byte> vec_salt16(16, std::byte{0xAB});
  std::vector<std::byte> vec_salt17{vec_salt16};
  vec_salt17.push_back(std::byte{0xCD});
  const std::array<std::byte, 16> arr_a{
      cppxls::core::rc4_block_key(vec_pw, vec_salt16, 3)};
  const std::array<std::byte, 16> arr_b{
      cppxls::core::rc4_block_key(vec_pw, vec_salt17, 3)};
  if (arr_a != arr_b) {
    std::println("oversized salt not clamped");
    return 1;
  }
  return 0;
}

auto case_crypt_idempotent() -> int {
  const std::u16string str16_pw{u"pw"};
  ByteBuilder bb_xor_stream{};
  fn_bb_u2(bb_xor_stream, kU2RecBof);
  fn_bb_u2(bb_xor_stream, 4);
  fn_bb_u2(bb_xor_stream, kU2Biff8);
  fn_bb_u2(bb_xor_stream, kU2SubGlobals);
  const std::uint16_t u2_verify{static_cast<std::uint16_t>(
      cppxls::core::xor_verify_word(str16_pw) ^ 0xCE4B)};
  fn_bb_u2(bb_xor_stream, kU2RecFilePass);
  fn_bb_u2(bb_xor_stream, 6);
  fn_bb_u2(bb_xor_stream, 0x0000);
  fn_bb_u2(bb_xor_stream, 0x0000);
  fn_bb_u2(bb_xor_stream, u2_verify);
  fn_bb_u2(bb_xor_stream, kU2RecNumber);
  fn_bb_u2(bb_xor_stream, 14);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_f8(bb_xor_stream, 1.0);
  fn_bb_u2(bb_xor_stream, kU2RecEof);
  fn_bb_u2(bb_xor_stream, 0);
  std::vector<std::byte> vec_xor{bb_xor_stream.vec_bytes};
  const auto res_dec{cppxls::core::decrypt_workbook_stream(
      vec_xor, std::optional<std::u16string_view>{
                   std::u16string_view{str16_pw}})};
  if (!res_dec) {
    std::println("first decrypt failed: {}", res_dec.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_snapshot{vec_xor};
  const auto res_dec2{cppxls::core::decrypt_workbook_stream(
      vec_xor, std::optional<std::u16string_view>{
                   std::u16string_view{str16_pw}})};
  if (!res_dec2) {
    std::println("second decrypt failed: {}", res_dec2.error().str_message);
    return 1;
  }
  if (vec_xor != vec_snapshot) {
    std::println("second decrypt mutated stream");
    return 1;
  }
  return 0;
}

auto case_crypt_pw_length_codes() -> int {
  cppxls::xls::WriteWorkbook wwb_out{};
  cppxls::xls::WriteSheet sheet_out{};
  sheet_out.str_name = "S";
  sheet_out.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 1.0}};
  wwb_out.vec_sheets = {std::move(sheet_out)};
  const auto fn_code{[](const auto& res_source) -> cppxls::core::ErrorCode {
    return res_source ? cppxls::core::ErrorCode::kOk
                      : res_source.error().e_code;
  }};
  const auto res_enc{cppxls::xls::write_workbook_bytes(wwb_out, "secret")};
  if (!res_enc) {
    std::println("encrypted write failed: {}", res_enc.error().str_message);
    return 1;
  }
  std::string str_cjk{};
  for (std::size_t st_i{0}; st_i < 256; ++st_i) {
    str_cjk += "\xE4\xB8\xAD";
  }
  std::vector<std::tuple<std::string_view, std::string,
                        cppxls::core::ErrorCode>>
      vec_read{};
  vec_read.emplace_back("rc4 256 ascii units", std::string(256, 'x'),
                        cppxls::core::ErrorCode::kInvalid);
  vec_read.emplace_back("rc4 256 cjk units", str_cjk,
                        cppxls::core::ErrorCode::kInvalid);
  vec_read.emplace_back("rc4 255 ascii units wrong", std::string(255, 'x'),
                        cppxls::core::ErrorCode::kWrongPassword);
  vec_read.emplace_back("rc4 255 cjk units wrong", str_cjk.substr(0, 255 * 3),
                        cppxls::core::ErrorCode::kWrongPassword);
  vec_read.emplace_back("rc4 no password", std::string{},
                        cppxls::core::ErrorCode::kUnsupportedEncryption);
  for (const auto& [str_what, str_pw, e_want] : vec_read) {
    const auto res_cur{cppxls::xls::open_workbook_buffer(
        *res_enc, cppxls::core::OpenMode::eFull, str_pw)};
    if (fn_code(res_cur) != e_want) {
      std::println("{}: code {} want {}", str_what,
                   cppxls::core::error_text(fn_code(res_cur)),
                   cppxls::core::error_text(e_want));
      return 1;
    }
  }
  ByteBuilder bb_xor_stream{};
  fn_bb_u2(bb_xor_stream, kU2RecBof);
  fn_bb_u2(bb_xor_stream, 4);
  fn_bb_u2(bb_xor_stream, kU2Biff8);
  fn_bb_u2(bb_xor_stream, kU2SubGlobals);
  fn_bb_u2(bb_xor_stream, kU2RecFilePass);
  fn_bb_u2(bb_xor_stream, 6);
  fn_bb_u2(bb_xor_stream, 0x0000);
  fn_bb_u2(bb_xor_stream, 0x0000);
  fn_bb_u2(bb_xor_stream, 0xCE4B);
  fn_bb_u2(bb_xor_stream, kU2RecNumber);
  fn_bb_u2(bb_xor_stream, 14);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_u2(bb_xor_stream, 0);
  fn_bb_f8(bb_xor_stream, 1.0);
  fn_bb_u2(bb_xor_stream, kU2RecEof);
  fn_bb_u2(bb_xor_stream, 0);
  constexpr std::array<std::pair<std::size_t, cppxls::core::ErrorCode>, 6>
      arr_xor{{{0, cppxls::core::ErrorCode::kInvalid},
                {1, cppxls::core::ErrorCode::kWrongPassword},
                {15, cppxls::core::ErrorCode::kWrongPassword},
                {16, cppxls::core::ErrorCode::kInvalid},
                {17, cppxls::core::ErrorCode::kInvalid},
                {256, cppxls::core::ErrorCode::kInvalid}}};
  for (const auto& [u8_units, e_want] : arr_xor) {
    std::vector<std::byte> vec_xor{bb_xor_stream.vec_bytes};
    const std::u16string str16_pw(u8_units, u'x');
    const std::u16string_view str16_view{str16_pw};
    const auto res_cur{cppxls::core::decrypt_workbook_stream(
        vec_xor, std::optional<std::u16string_view>{str16_view})};
    if (fn_code(res_cur) != e_want) {
      std::println("xor {} units: code {} want {}", u8_units,
                   cppxls::core::error_text(fn_code(res_cur)),
                   cppxls::core::error_text(e_want));
      return 1;
    }
  }
  constexpr std::array<std::string_view, 2> arr_mode_names{"full", "fast"};
  for (std::size_t st_m{0}; st_m < arr_mode_names.size(); ++st_m) {
    const cppxls::xls::SaveMode e_mode{
        st_m == 0 ? cppxls::xls::SaveMode::eFull
                  : cppxls::xls::SaveMode::eFastWrite};
    const std::string_view str_mode{arr_mode_names[st_m]};
    const auto res_long{cppxls::xls::write_workbook_bytes(
        wwb_out, e_mode, std::string(256, 'x'))};
    const auto res_cjk{
        cppxls::xls::write_workbook_bytes(wwb_out, e_mode, str_cjk)};
    const auto res_empty{
        cppxls::xls::write_workbook_bytes(wwb_out, e_mode, std::string_view{})};
    if (fn_code(res_long) != cppxls::core::ErrorCode::kInvalid ||
        fn_code(res_cjk) != cppxls::core::ErrorCode::kInvalid ||
        fn_code(res_empty) != cppxls::core::ErrorCode::kInvalid) {
      std::println("mode {}: write password length codes {} {} {}", str_mode,
                   cppxls::core::error_text(fn_code(res_long)),
                   cppxls::core::error_text(fn_code(res_cjk)),
                   cppxls::core::error_text(fn_code(res_empty)));
      return 1;
    }
    const std::string str_pw_255{str_cjk.substr(0, 255 * 3)};
    const auto res_ok{
        cppxls::xls::write_workbook_bytes(wwb_out, e_mode, str_pw_255)};
    if (!res_ok) {
      std::println("mode {}: 255-unit password rejected: {}", str_mode,
                   res_ok.error().str_message);
      return 1;
    }
    const auto res_open{cppxls::xls::open_workbook_buffer(
        *res_ok, cppxls::core::OpenMode::eFull, str_pw_255)};
    if (!res_open) {
      std::println("mode {}: 255-unit password reopen failed: {}", str_mode,
                   res_open.error().str_message);
      return 1;
    }
  }
  if (fn_code(
          cppxls::xls::write_workbook_bytes(wwb_out, std::string(256, 'x'))) !=
      cppxls::core::ErrorCode::kInvalid) {
    std::println("bytes overload accepted 256-unit password");
    return 1;
  }
  const std::filesystem::path pth_tmp{"xls_pw_length.tmp"};
  const auto res_file{cppxls::xls::write_workbook_file(pth_tmp, wwb_out,
                                                       std::string(256, 'x'))};
  if (fn_code(res_file) != cppxls::core::ErrorCode::kInvalid ||
      std::filesystem::exists(pth_tmp)) {
    std::println("file overload 256-unit password: code {} exists {}",
                 cppxls::core::error_text(fn_code(res_file)),
                 std::filesystem::exists(pth_tmp));
    return 1;
  }
  return 0;
}

auto case_crypt_read_pw_utf8() -> int {
  cppxls::xls::WriteWorkbook wwb_out{};
  cppxls::xls::WriteSheet sheet_out{};
  sheet_out.str_name = "S";
  sheet_out.vec_cells = {
      cppxls::xls::WriteCell{.u4_row = 0, .u4_col = 0, .fp8_value = 1.0}};
  wwb_out.vec_sheets = {std::move(sheet_out)};
  const auto fn_code{[](const auto& res_source) -> cppxls::core::ErrorCode {
    return res_source ? cppxls::core::ErrorCode::kOk
                      : res_source.error().e_code;
  }};
  const auto fn_want{[](std::string_view str_what,
                        cppxls::core::ErrorCode e_got,
                        cppxls::core::ErrorCode e_want,
                        std::size_t st_sample) -> bool {
    if (e_got != e_want) {
      std::println("sample {} {}: code {} want {}", st_sample, str_what,
                   cppxls::core::error_text(e_got),
                   cppxls::core::error_text(e_want));
      return false;
    }
    return true;
  }};
  const std::filesystem::path pth_enc{"xls_read_pw_enc.tmp"};
  const std::filesystem::path pth_plain{"xls_read_pw_plain.tmp"};
  std::error_code ec_remove{};
  std::filesystem::remove(pth_enc, ec_remove);
  std::filesystem::remove(pth_plain, ec_remove);
  const auto res_plain{cppxls::xls::write_workbook_bytes(wwb_out)};
  const auto res_enc{cppxls::xls::write_workbook_bytes(wwb_out, "secret")};
  const auto res_file_enc{
      cppxls::xls::write_workbook_file(pth_enc, wwb_out, "secret")};
  const auto res_file_plain{
      cppxls::xls::write_workbook_file(pth_plain, wwb_out)};
  if (!res_plain || !res_enc || !res_file_enc || !res_file_plain) {
    std::println("fixture write failed");
    return 1;
  }
  constexpr std::array<std::string_view, 5> arr_bad{
      "\x80", "secret\xC0", "\xED\xA0\x80", "pw\xE4\xB8", "\xFF"};
  bool b_ok{true};
  for (std::size_t st_bad{0}; st_bad < arr_bad.size() && b_ok; ++st_bad) {
    const std::string str_bad{arr_bad[st_bad]};
    b_ok = fn_want("encrypted buffer full",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_enc, cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("encrypted buffer fast",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_enc, cppxls::core::OpenMode::eFastRead, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("encrypted owned",
                   fn_code(cppxls::xls::open_workbook_owned(
                       std::vector<std::byte>{*res_enc},
                       cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("encrypted file",
                   fn_code(cppxls::xls::open_workbook_file(
                       pth_enc, cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("plain buffer",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_plain, cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad) &&
           fn_want("plain file",
                   fn_code(cppxls::xls::open_workbook_file(
                       pth_plain, cppxls::core::OpenMode::eFull, str_bad)),
                   cppxls::core::ErrorCode::kInvalid, st_bad);
  }
  if (b_ok) {
    b_ok = fn_want("encrypted no password",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_enc, cppxls::core::OpenMode::eFull, "")),
                   cppxls::core::ErrorCode::kUnsupportedEncryption, 0) &&
           fn_want("plain no password full",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_plain, cppxls::core::OpenMode::eFull, "")),
                   cppxls::core::ErrorCode::kOk, 0) &&
           fn_want("plain no password fast",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_plain, cppxls::core::OpenMode::eFastRead, "")),
                   cppxls::core::ErrorCode::kOk, 0) &&
           fn_want("plain no password file",
                   fn_code(cppxls::xls::open_workbook_file(
                       pth_plain, cppxls::core::OpenMode::eFull, "")),
                   cppxls::core::ErrorCode::kOk, 0);
  }
  const char ch_pw[]{"pw \xE6\xB5\x8B\xE8\xAF\x95"};
  for (const cppxls::xls::SaveMode e_save :
       {cppxls::xls::SaveMode::eFull, cppxls::xls::SaveMode::eFastWrite}) {
    if (!b_ok) {
      break;
    }
    const auto res_e{cppxls::xls::write_workbook_bytes(wwb_out, e_save, ch_pw)};
    if (!res_e) {
      std::println("unicode password write failed: {}",
                   res_e.error().str_message);
      b_ok = false;
      break;
    }
    for (const cppxls::core::OpenMode e_open :
         {cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead}) {
      const auto res_o{
          cppxls::xls::open_workbook_buffer(*res_e, e_open, ch_pw)};
      if (!res_o) {
        std::println("unicode password reopen failed: {}",
                     res_o.error().str_message);
        b_ok = false;
      }
    }
    b_ok = b_ok &&
           fn_want("unicode password with ascii guess",
                   fn_code(cppxls::xls::open_workbook_buffer(
                       *res_e, cppxls::core::OpenMode::eFull, "secret")),
                   cppxls::core::ErrorCode::kWrongPassword, 0);
  }
  if (b_ok) {
    b_ok = fn_want("file with password",
                   fn_code(cppxls::xls::open_workbook_file(
                       pth_enc, cppxls::core::OpenMode::eFull, "secret")),
                   cppxls::core::ErrorCode::kOk, 0);
  }
  std::filesystem::remove(pth_enc, ec_remove);
  std::filesystem::remove(pth_plain, ec_remove);
  return b_ok ? 0 : 1;
}

}
