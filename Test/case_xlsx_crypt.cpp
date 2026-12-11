import std;
import cppxls.core;
import cppxls.xlsx;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"

namespace cppxls::test::unit {

auto case_xlsx_agile_kat() -> int {
  const auto res_ooxml{cppxls::core::ooxml_agile_key(
      t_hex("4c725d45dc610f939412a04da7910466"), "SHA512", 100000, 256,
      t_hex("a16cd5165a7ab9d271113ed386a78cf49692e8e527b0c5fc0055ed080b7cb94b"),
      "Password1234_")};
  if (!res_ooxml) {
    std::println("agile kat failed: {}", res_ooxml.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_want{t_hex(
      "40206609d9faadf24b076aebf2c435b74292c8b8a7aa81bc679be89711b02ac2")};
  return *res_ooxml == vec_want ? 0 : 1;
}

auto case_xlsx_std_kat() -> int {
  const auto res_ooxml{cppxls::core::ooxml_standard_key(
      t_hex("e88266490c5bd1eebd2b4394e3f830ef"), 128, "Password1234_")};
  if (!res_ooxml) {
    std::println("std kat failed: {}", res_ooxml.error().str_message);
    return 1;
  }
  const std::vector<std::byte> vec_want{
      t_hex("40b13a71f90b966e375408f2d181a1aa")};
  return *res_ooxml == vec_want ? 0 : 1;
}

auto case_xlsx_agile_roundtrip() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\"><v>7.25</v></c>"
      "<c r=\"B1\" t=\"inlineStr\"><is><t>enc</t></is></c></row></sheetData>";
  spec_out.str_sst = "<si><t>x</t></si>";
  const std::vector<std::byte> vec_zip{make_xlsx(spec_out)};
  const std::vector<std::byte> vec_ole{t_agile_ole(vec_zip, "pw1", 64)};
  const auto res_open{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "pw1")};
  if (!res_open) {
    std::println("agile open failed: {}", res_open.error().str_message);
    return 1;
  }
  if (!res_open->b_xlsx || res_open->vec_sheets.size() != 1) {
    return 1;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_open, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_ws, 0, 0)};
  const cppxls::core::Cell* p_b1{sheet_cell(*res_ws, 0, 1)};
  if (p_a1 == nullptr || p_a1->fp8_value != 7.25 || p_b1 == nullptr ||
      !p_b1->opt_str || *p_b1->opt_str != "enc") {
    return 1;
  }
  return 0;
}

auto case_xlsx_agile_wrong_pw() -> int {
  XlsxSpec spec_out{};
  const std::vector<std::byte> vec_ole{
      t_agile_ole(make_xlsx(spec_out), "pw1", 64)};
  const auto res_open{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "nope")};
  return !res_open && res_open.error().e_code ==
                          cppxls::core::ErrorCode::kWrongPassword
             ? 0
             : 1;
}

auto case_xlsx_agile_no_pw() -> int {
  XlsxSpec spec_out{};
  const std::vector<std::byte> vec_ole{
      t_agile_ole(make_xlsx(spec_out), "pw1", 64)};
  const auto res_open{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "")};
  return !res_open && res_open.error().e_code ==
                          cppxls::core::ErrorCode::kUnsupportedEncryption
             ? 0
             : 1;
}

auto case_xlsx_std_roundtrip() -> int {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"2\"><c r=\"C2\"><v>-1.5</v></c></row></sheetData>";
  auto res_ole{t_std_ole(make_xlsx(spec_out), "pw2")};
  if (!res_ole) {
    return 1;
  }
  const std::vector<std::byte> vec_ole{std::move(*res_ole)};
  const auto res_open{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "pw2")};
  if (!res_open) {
    std::println("std open failed: {}", res_open.error().str_message);
    return 1;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_open, 0)};
  if (!res_ws) {
    std::println("parse failed: {}", res_ws.error().str_message);
    return 1;
  }
  const cppxls::core::Cell* p_c2{sheet_cell(*res_ws, 1, 2)};
  return p_c2 != nullptr && p_c2->fp8_value == -1.5 ? 0 : 1;
}

auto case_xlsx_enc_bad_version() -> int {
  ByteBuilder bb_info{};
  fn_bb_u2(bb_info, 4);
  fn_bb_u2(bb_info, 3);
  fn_bb_u4(bb_info, 0);
  std::vector<std::byte> vec_info{fn_bb_take(bb_info)};
  vec_info.resize(4200, std::byte{0});
  const std::vector<std::byte> vec_pkg(4200, std::byte{0});
  const std::vector<std::byte> vec_ole{cppxls::test::make_ole2(
      "EncryptionInfo", vec_info, "EncryptedPackage", vec_pkg)};
  const auto res_open{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "pw")};
  return !res_open && res_open.error().e_code ==
                          cppxls::core::ErrorCode::kUnsupportedEncryption
             ? 0
             : 1;
}

auto case_xlsx_agile_bad_fields() -> int {
  const auto fn_info{
      [](std::string_view str_hash, std::string_view str_ver_in) {
        const std::string str_xml{
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<encryption xmlns=\"http://schemas.microsoft.com/office/2006/"
            "encryption\">"
            "<keyData saltSize=\"16\" blockSize=\"16\" keyBits=\"256\" "
            "hashSize=\"64\" cipherAlgorithm=\"AES\" "
            "cipherChaining=\"ChainingModeCBC\" hashAlgorithm=\"SHA512\" "
            "saltValue=\"AAAAAAAAAAAAAAAAAAAAAA==\"/>"
            "<keyEncryptors><keyEncryptor uri=\"http://schemas.microsoft.com/"
            "office/2006/keyEncryptor/password\">"
            "<p:encryptedKey xmlns:p=\"http://schemas.microsoft.com/office/"
            "2006/keyEncryptor/password\" spinCount=\"1\" saltSize=\"16\" "
            "blockSize=\"16\" keyBits=\"256\" hashSize=\"64\" "
            "cipherAlgorithm=\"AES\" cipherChaining=\"ChainingModeCBC\" "
            "hashAlgorithm=\""};
        const std::string str_tail{
            "\" saltValue=\"AAAAAAAAAAAAAAAAAAAAAA==\" "
            "encryptedVerifierHashInput=\""};
        const std::string str_tail2{
            "\" encryptedVerifierHashValue=\"AAAAAAAAAAAAAAAAAAAAAA==\" "
            "encryptedKeyValue=\"AAAAAAAAAAAAAAAAAAAAAA==\"/>"
            "</keyEncryptor></keyEncryptors></encryption>"};
        std::vector<std::byte> vec_info{
            std::byte{4}, std::byte{0}, std::byte{4}, std::byte{0},
            std::byte{0x40}, std::byte{0}, std::byte{0}, std::byte{0}};
        const std::string str_all{
            str_xml + std::string{str_hash} + str_tail +
            std::string{str_ver_in} + str_tail2};
        for (const char ch_in : str_all) {
          vec_info.push_back(static_cast<std::byte>(ch_in));
        }
        return vec_info;
      }};
  const std::vector<std::byte> vec_pkg(24, std::byte{0});
  {
    const auto res_ooxml{cppxls::core::ooxml_decrypt(
        fn_info("SHA512", "AAAAAAAAAAAA"), vec_pkg, "pw")};
    if (res_ooxml ||
        res_ooxml.error().e_code != cppxls::core::ErrorCode::kParse) {
      std::println("9-byte verifier accepted");
      return 1;
    }
  }
  {
    const auto res_ooxml{cppxls::core::ooxml_decrypt(
        fn_info("SHA1", "AAAAAAAAAAAAAAAAAAAAAA=="), vec_pkg, "pw")};
    if (res_ooxml ||
        res_ooxml.error().e_code != cppxls::core::ErrorCode::kParse) {
      std::println("SHA1+256 accepted");
      return 1;
    }
  }
  return 0;
}

auto case_xlsx_agile_long_secret() -> int {
  XlsxSpec spec_out{};
  const std::vector<std::byte> vec_ole{
      t_agile_ole(make_xlsx(spec_out), "pw1", 64, 48)};
  const auto res_open{cppxls::xlsx::open_xlsx_owned(
      std::vector<std::byte>{vec_ole}, cppxls::core::OpenMode::eFull, "pw1")};
  if (res_open || res_open.error().e_code != cppxls::core::ErrorCode::kParse) {
    std::println("48-byte secret accepted");
    return 1;
  }
  return 0;
}

}
