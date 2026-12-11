import std;
import cppxls.core;
import cppxls.xlsx;
import cppxls.test.fixture;

#include "unit_cases.hpp"
#include "unit_common.hpp"
#include "xml_fixtures.hpp"

namespace cppxls::test::unit {

namespace {

struct NestingProbe {
  cppxls::core::ErrorCode e_code{cppxls::core::ErrorCode::kOk};
  std::string str_text{};
};

constexpr std::size_t kStSstTextDepth{3};

constexpr std::size_t kStSheetIsDepth{5};

constexpr std::size_t kStNestingDeep{4096};

[[nodiscard]] auto fn_nesting_text(std::size_t st_wrap) -> std::string {
  std::string str_out{"a"};
  str_out.reserve(st_wrap * 7 + 1);
  for (std::size_t st_i{0}; st_i < st_wrap; ++st_i) {
    str_out += "<x>";
  }
  str_out += "b";
  for (std::size_t st_i{0}; st_i < st_wrap; ++st_i) {
    str_out += "</x>";
  }
  return str_out;
}

[[nodiscard]] auto fn_nesting_spec_sst(std::size_t st_depth) -> XlsxSpec {
  XlsxSpec spec_out{};
  spec_out.str_sst =
      "<si><t>" + fn_nesting_text(st_depth - kStSstTextDepth) + "</t></si>";
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row></sheetData>";
  return spec_out;
}

[[nodiscard]] auto fn_nesting_spec_sheet(std::size_t st_depth) -> XlsxSpec {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is>" +
      fn_nesting_text(st_depth - kStSheetIsDepth) +
      "</is></c></row></sheetData>";
  return spec_out;
}

[[nodiscard]] auto fn_nesting_spec_sheet_skipped(std::size_t st_depth)
    -> XlsxSpec {
  XlsxSpec spec_out{};
  spec_out.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><junk>" +
      fn_nesting_text(st_depth - kStSheetIsDepth) +
      "</junk><is><t>ab</t></is></c></row></sheetData>";
  return spec_out;
}

[[nodiscard]] auto fn_nesting_probe_scan(std::size_t st_depth)
    -> NestingProbe {
  NestingProbe probe_out{};
  const std::string str_xml{"<r>" + fn_nesting_text(st_depth - 1) + "</r>"};
  std::vector<std::byte> vec_part{};
  for (const char ch_in : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch_in));
  }
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    probe_out.e_code = res_cur.error().e_code;
    return probe_out;
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      probe_out.e_code = res_kind.error().e_code;
      return probe_out;
    }
    if (*res_kind == cppxls::core::XmlKind::kEnd) {
      return probe_out;
    }
    if (*res_kind == cppxls::core::XmlKind::kText) {
      probe_out.str_text.append(cppxls::core::xml_value(*res_cur));
    }
  }
}

[[nodiscard]] auto fn_nesting_probe_full(const XlsxSpec& spec_source,
                                         cppxls::core::OpenMode e_mode)
    -> NestingProbe {
  NestingProbe probe_out{};
  auto res_open{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec_source), e_mode)};
  if (!res_open) {
    probe_out.e_code = res_open.error().e_code;
    return probe_out;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res_open, 0)};
  if (!res_ws) {
    probe_out.e_code = res_ws.error().e_code;
    return probe_out;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_ws, 0, 0)};
  if (p_a1 != nullptr) {
    probe_out.str_text = cppxls::core::cell_text(*res_open, *p_a1).str_value;
  }
  return probe_out;
}

[[nodiscard]] auto fn_nesting_probe_seq(const XlsxSpec& spec_source)
    -> NestingProbe {
  NestingProbe probe_out{};
  auto res_seq{cppxls::xlsx::seq_open_owned(make_xlsx(spec_source), {})};
  if (!res_seq) {
    probe_out.e_code = res_seq.error().e_code;
    return probe_out;
  }
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res_seq)};
  if (!res_sheet) {
    probe_out.e_code = res_sheet.error().e_code;
    return probe_out;
  }
  if (*res_sheet) {
    const auto res_cell{cppxls::xlsx::seq_cell_next(*res_seq)};
    if (!res_cell) {
      probe_out.e_code = res_cell.error().e_code;
      return probe_out;
    }
    if (*res_cell) {
      probe_out.str_text.assign((*res_cell)->str_text);
    }
  }
  return probe_out;
}

[[nodiscard]] auto fn_nesting_check(std::string_view str_what,
                                    const NestingProbe& probe_source,
                                    cppxls::core::ErrorCode e_want) -> bool {
  if (probe_source.e_code != e_want) {
    std::println(std::cerr, "{}: code {} want {}", str_what,
                 cppxls::core::error_text(probe_source.e_code),
                 cppxls::core::error_text(e_want));
    return false;
  }
  if (probe_source.e_code == cppxls::core::ErrorCode::kOk &&
      probe_source.str_text != "ab") {
    std::println(std::cerr, "{}: text wrong: [{}]", str_what,
                 probe_source.str_text);
    return false;
  }
  return true;
}

struct ScanTrace {
  cppxls::core::ErrorCode e_code{cppxls::core::ErrorCode::kOk};
  std::string str_trace{};
};

[[nodiscard]] auto fn_scan_trace(std::string_view str_xml) -> ScanTrace {
  std::vector<std::byte> vec_part{};
  for (const char ch_in : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch_in));
  }
  ScanTrace trace_out{};
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    trace_out.e_code = res_cur.error().e_code;
    return trace_out;
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      trace_out.e_code = res_kind.error().e_code;
      return trace_out;
    }
    if (*res_kind == cppxls::core::XmlKind::kEnd) {
      return trace_out;
    }
    if (*res_kind == cppxls::core::XmlKind::kElem) {
      trace_out.str_trace += '[';
      trace_out.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_local_name(*res_cur));
      for (const auto& pair_a : res_cur->vec_attrs) {
        trace_out.str_trace += ' ';
        trace_out.str_trace += fn_scan_trace_esc(pair_a.first);
        trace_out.str_trace += "=\"";
        trace_out.str_trace += fn_scan_trace_esc(pair_a.second);
        trace_out.str_trace += '"';
      }
      trace_out.str_trace += cppxls::core::xml_empty(*res_cur) ? "/]" : "]";
      continue;
    }
    if (*res_kind == cppxls::core::XmlKind::kEndElem) {
      trace_out.str_trace += "[/";
      trace_out.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_local_name(*res_cur));
      trace_out.str_trace += ']';
      continue;
    }
    if (*res_kind == cppxls::core::XmlKind::kText) {
      trace_out.str_trace += '{';
      trace_out.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_value(*res_cur));
      trace_out.str_trace += '}';
    }
  }
}

[[nodiscard]] auto fn_scan_row_ok(std::string_view str_what,
                                  std::string_view str_xml, bool b_accept,
                                  std::string_view str_want) -> bool {
  const ScanTrace trace_source{fn_scan_trace(str_xml)};
  if (!b_accept) {
    if (trace_source.e_code == cppxls::core::ErrorCode::kOk) {
      std::println(std::cerr, "{}: accepted, want kParse: [{}]", str_what,
                   trace_source.str_trace);
      return false;
    }
    if (trace_source.e_code != cppxls::core::ErrorCode::kParse) {
      std::println(std::cerr, "{}: code {} want {}", str_what,
                   cppxls::core::error_text(trace_source.e_code),
                   cppxls::core::error_text(cppxls::core::ErrorCode::kParse));
      return false;
    }
    return true;
  }
  if (trace_source.e_code != cppxls::core::ErrorCode::kOk ||
      trace_source.str_trace != str_want) {
    std::println(std::cerr, "{}: code {} trace [{}] want [{}]", str_what,
                 cppxls::core::error_text(trace_source.e_code),
                 trace_source.str_trace, str_want);
    return false;
  }
  return true;
}

[[nodiscard]] auto fn_scan_lookup(std::string_view str_xml,
                                  std::string_view str_name) -> std::string {
  std::vector<std::byte> vec_part{};
  for (const char ch_in : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch_in));
  }
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    return "<reject>";
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      return "<reject>";
    }
    if (*res_kind == cppxls::core::XmlKind::kElem) {
      const auto opt_v{cppxls::core::xml_attr(*res_cur, str_name)};
      return opt_v ? fn_scan_trace_esc(*opt_v) : std::string{"<none>"};
    }
    if (*res_kind == cppxls::core::XmlKind::kEnd) {
      return "<none>";
    }
  }
}

}

auto case_xml_scan_gates() -> int {
  const auto fn_drain = [](std::string_view str_xml) {
    std::vector<std::byte> vec_part{};
    for (const char ch_in : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch_in));
    }
    auto res_cur{cppxls::core::xml_open(vec_part)};
    if (!res_cur) {
      return std::optional<cppxls::core::XmlKind>{};
    }
    while (true) {
      const auto res_kind{cppxls::core::xml_next(*res_cur)};
      if (!res_kind) {
        return std::optional<cppxls::core::XmlKind>{};
      }
      if (*res_kind == cppxls::core::XmlKind::kEnd) {
        return std::optional{*res_kind};
      }
    }
  };
  for (const ScanRow& srow_cur : kArrGateRows) {
    const std::optional<cppxls::core::XmlKind> opt_end{
        fn_drain(srow_cur.str_xml)};
    if (srow_cur.b_accept != opt_end.has_value()) {
      std::println("gate {} accept={} got-end={}", srow_cur.str_label,
                   srow_cur.b_accept, opt_end.has_value());
      return 1;
    }
  }
  {
    const std::string str_xml{kStrGateEol};
    std::vector<std::byte> vec_part{};
    for (const char ch_in : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch_in));
    }
    auto res_cur{cppxls::core::xml_open(vec_part)};
    if (!res_cur) {
      return 1;
    }
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind || *res_kind != cppxls::core::XmlKind::kElem) {
      return 1;
    }
    const auto opt_t{cppxls::core::xml_attr_view(*res_cur, "t")};
    if (!opt_t || *opt_t != "x y") {
      std::println("attr ws fold wrong: [{}]", opt_t ? *opt_t : "?");
      return 1;
    }
    const auto res_text{cppxls::core::xml_next(*res_cur)};
    if (!res_text || *res_text != cppxls::core::XmlKind::kText ||
        cppxls::core::xml_value(*res_cur) != "a\nb\nc") {
      std::println("text eol norm wrong: [{}]",
                   std::string{cppxls::core::xml_value(*res_cur)});
      return 1;
    }
  }
  return 0;
}

auto case_xml_depth_limit() -> int {
  constexpr std::array<std::size_t, 3> arr_depth{256, 257, kStNestingDeep};
  constexpr std::array<cppxls::core::ErrorCode, 3> arr_want{
      cppxls::core::ErrorCode::kOk, cppxls::core::ErrorCode::kParse,
      cppxls::core::ErrorCode::kParse};
  constexpr std::array<cppxls::core::OpenMode, 2> arr_modes{
      cppxls::core::OpenMode::kFull, cppxls::core::OpenMode::kFastRead};
  bool b_ok{true};
  for (std::size_t st_d{0}; st_d < arr_depth.size(); ++st_d) {
    const std::size_t st_depth{arr_depth[st_d]};
    const cppxls::core::ErrorCode e_want{arr_want[st_d]};
    b_ok = fn_nesting_check(std::format("scanner depth {}", st_depth),
                            fn_nesting_probe_scan(st_depth), e_want) &&
           b_ok;
    for (const cppxls::core::OpenMode e_mode : arr_modes) {
      const std::string_view str_mode{
          e_mode == cppxls::core::OpenMode::kFull ? "full" : "fast"};
      b_ok = fn_nesting_check(
                 std::format("full sst depth {} mode {}", st_depth, str_mode),
                 fn_nesting_probe_full(fn_nesting_spec_sst(st_depth), e_mode),
                 e_want) &&
             b_ok;
    }
    b_ok =
        fn_nesting_check(std::format("full sheet depth {}", st_depth),
                         fn_nesting_probe_full(fn_nesting_spec_sheet(st_depth),
                                               cppxls::core::OpenMode::kFull),
                         e_want) &&
        b_ok;
    b_ok = fn_nesting_check(
               std::format("full sheet skipped subtree depth {}", st_depth),
               fn_nesting_probe_full(fn_nesting_spec_sheet_skipped(st_depth),
                                     cppxls::core::OpenMode::kFull),
               e_want) &&
           b_ok;
    b_ok = fn_nesting_check(std::format("seq sst depth {}", st_depth),
                            fn_nesting_probe_seq(fn_nesting_spec_sst(st_depth)),
                            e_want) &&
           b_ok;
    b_ok = fn_nesting_check(
               std::format("seq sheet depth {}", st_depth),
               fn_nesting_probe_seq(fn_nesting_spec_sheet(st_depth)), e_want) &&
           b_ok;
    b_ok = fn_nesting_check(
               std::format("seq sheet skipped subtree depth {}", st_depth),
               fn_nesting_probe_seq(fn_nesting_spec_sheet_skipped(st_depth)),
               e_want) &&
           b_ok;
  }
  return b_ok ? 0 : 1;
}

auto case_xml_scan_conformance() -> int {
  const auto fn_row = [&](std::string_view str_what, std::string_view str_xml,
                          bool b_accept, std::string_view str_want) -> bool {
    const ScanTrace trace_source{fn_scan_trace(str_xml)};
    if (!b_accept) {
      if (trace_source.e_code == cppxls::core::ErrorCode::kOk) {
        std::println(std::cerr, "{}: accepted, want kParse: [{}]", str_what,
                     trace_source.str_trace);
        return false;
      }
      if (trace_source.e_code != cppxls::core::ErrorCode::kParse) {
        std::println(std::cerr, "{}: code {} want {}", str_what,
                     cppxls::core::error_text(trace_source.e_code),
                     cppxls::core::error_text(cppxls::core::ErrorCode::kParse));
        return false;
      }
      return true;
    }
    if (trace_source.e_code != cppxls::core::ErrorCode::kOk ||
        trace_source.str_trace != str_want) {
      std::println(std::cerr, "{}: code {} trace [{}] want [{}]", str_what,
                   cppxls::core::error_text(trace_source.e_code),
                   trace_source.str_trace, str_want);
      return false;
    }
    return true;
  };
  bool b_ok{true};
  for (const ScanNameCp& namecp_cp : kArrScanNameCp) {
    const std::string str_name{fn_scan_utf8(namecp_cp.u4_cp)};
    const std::string str_esc{fn_scan_trace_esc(str_name)};
    const std::string str_elem{"<" + str_name + "/>"};
    const std::string str_elem_char{"<r" + str_name + "/>"};
    const std::string str_attr{"<r " + str_name + "=\"1\"/>"};
    const std::string str_attr_char{"<r a" + str_name + "=\"1\"/>"};
    b_ok = fn_row(std::format("name cp {:#x} element start", namecp_cp.u4_cp),
                  str_elem, namecp_cp.b_start, "[" + str_esc + "/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} element char", namecp_cp.u4_cp),
                  str_elem_char, namecp_cp.b_char, "[r" + str_esc + "/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} attr start", namecp_cp.u4_cp),
                  str_attr, namecp_cp.b_start, "[r " + str_esc + "=\"1\"/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} attr char", namecp_cp.u4_cp),
                  str_attr_char, namecp_cp.b_char,
                  "[r a" + str_esc + "=\"1\"/]") &&
           b_ok;
  }
  for (const ScanRow& srow_cur : kArrScanNameRows) {
    b_ok = fn_row(srow_cur.str_label, srow_cur.str_xml, srow_cur.b_accept,
                  srow_cur.str_trace) &&
           b_ok;
  }
  for (const std::string_view str_bad : kArrScanNameBad) {
    const std::string str_elem{"<" + std::string{str_bad} + "/>"};
    const std::string str_attr{"<r " + std::string{str_bad} + "=\"1\"/>"};
    b_ok = fn_row("bad utf8 name element", str_elem, false, "") && b_ok;
    b_ok = fn_row("bad utf8 name attr", str_attr, false, "") && b_ok;
  }
  const auto fn_cdata_doc = [](std::string_view str_mid) {
    return "<r><![CDATA[a" + std::string{str_mid} + "b]]></r>";
  };
  for (std::uint32_t u4_cp{0}; u4_cp <= 0x20; ++u4_cp) {
    const std::string str_mid{fn_scan_utf8(u4_cp)};
    const bool b_ok_cp{u4_cp == 0x09 || u4_cp == 0x0A || u4_cp == 0x0D ||
                       u4_cp == 0x20};
    std::string str_want{};
    if (b_ok_cp) {
      const std::string_view str_show{u4_cp == 0x0D
                                          ? std::string_view{"\n"}
                                          : std::string_view{str_mid}};
      str_want = "[r]{a" + fn_scan_trace_esc(str_show) + "b}[/r]";
    }
    b_ok = fn_row(std::format("cdata cp {:#x}", u4_cp), fn_cdata_doc(str_mid),
                  b_ok_cp, str_want) &&
           b_ok;
  }
  for (const std::string_view str_bad : kArrScanCdataBad) {
    b_ok = fn_row("cdata bad utf8", fn_cdata_doc(str_bad), false, "") && b_ok;
  }
  for (const std::uint32_t u4_cp :
       {0x7F, 0xB7, 0xFDD0, 0xFFFD, 0x10000, 0x10FFFF}) {
    const std::string str_mid{fn_scan_utf8(u4_cp)};
    b_ok = fn_row(std::format("cdata cp {:#x}", u4_cp), fn_cdata_doc(str_mid),
                  true, "[r]{a" + fn_scan_trace_esc(str_mid) + "b}[/r]") &&
           b_ok;
  }
  for (const std::uint32_t u4_cp : {0xFFFE, 0xFFFF, 0x110000}) {
    b_ok = fn_row(std::format("cdata cp {:#x}", u4_cp),
                  fn_cdata_doc(fn_scan_utf8(u4_cp)), false, "") &&
           b_ok;
  }
  for (const ScanRow& srow_cur : kArrScanTextRows) {
    b_ok = fn_row(srow_cur.str_label, srow_cur.str_xml, srow_cur.b_accept,
                  srow_cur.str_trace) &&
           b_ok;
  }
  for (const ScanRow& srow_cur : kArrScanAttrRows) {
    b_ok = fn_row(srow_cur.str_label, srow_cur.str_xml, srow_cur.b_accept,
                  srow_cur.str_trace) &&
           b_ok;
  }
  {
    XlsxSpec spec_out{};
    spec_out.str_sst = kStrConfSst;
    spec_out.str_styles = kStrConfStyles;
    spec_out.str_sheet1 = kStrConfSheet;
    constexpr std::array<cppxls::core::OpenMode, 2> arr_modes{
        cppxls::core::OpenMode::kFull, cppxls::core::OpenMode::kFastRead};
    for (const cppxls::core::OpenMode e_mode : arr_modes) {
      const std::string_view str_mode{
          e_mode == cppxls::core::OpenMode::kFull ? "full" : "fast"};
      auto res_cur{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec_out), e_mode)};
      if (!res_cur) {
        std::println(std::cerr, "full mode {} open failed: {}", str_mode,
                     res_cur.error().str_message);
        b_ok = false;
        continue;
      }
      if (res_cur->vec_sst.size() != 2 || res_cur->vec_sst[0] != "a\rb" ||
          res_cur->vec_sst[1] != "c\nd") {
        std::println(std::cerr, "full mode {} sst wrong: {}", str_mode,
                     res_cur->vec_sst.size() == 2
                         ? std::format("[{}] [{}]",
                                       fn_scan_trace_esc(res_cur->vec_sst[0]),
                                       fn_scan_trace_esc(res_cur->vec_sst[1]))
                         : std::format("n={}", res_cur->vec_sst.size()));
        b_ok = false;
      }
      if (res_cur->vec_formats.size() != 2 ||
          res_cur->vec_formats[0].str_value != "a b" ||
          res_cur->vec_formats[1].str_value != "c\rd") {
        std::println(
            std::cerr, "full mode {} formats wrong: {}", str_mode,
            res_cur->vec_formats.size() == 2
                ? std::format(
                      "[{}] [{}]",
                      fn_scan_trace_esc(res_cur->vec_formats[0].str_value),
                      fn_scan_trace_esc(res_cur->vec_formats[1].str_value))
                : std::format("n={}", res_cur->vec_formats.size()));
        b_ok = false;
      }
    }
    auto res_seq{cppxls::xlsx::seq_open_owned(make_xlsx(spec_out), {})};
    if (!res_seq) {
      std::println(std::cerr, "seq open failed: {}",
                   res_seq.error().str_message);
      b_ok = false;
    } else {
      cppxls::xlsx::SeqStream& stream_state{*res_seq};
      const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream_state)};
      const auto res_c1{cppxls::xlsx::seq_cell_next(stream_state)};
      const auto res_c2{cppxls::xlsx::seq_cell_next(stream_state)};
      const auto fn_cell = [&](const auto& res_cell) -> std::string {
        return res_cell && *res_cell ? fn_scan_trace_esc((*res_cell)->str_text)
                                     : std::string{"-"};
      };
      if (!res_sheet || !res_c1 || !*res_c1 || (*res_c1)->str_text != "a\rb" ||
          !res_c2 || !*res_c2 || (*res_c2)->str_text != "c\nd") {
        std::println(std::cerr, "seq sst wrong: [{}] [{}]", fn_cell(res_c1),
                     fn_cell(res_c2));
        b_ok = false;
      }
      if (stream_state.vec_formats.size() != 2 ||
          stream_state.vec_formats[0].str_value != "a b" ||
          stream_state.vec_formats[1].str_value != "c\rd") {
        std::println(
            std::cerr, "seq formats wrong: {}",
            stream_state.vec_formats.size() == 2
                ? std::format(
                      "[{}] [{}]",
                      fn_scan_trace_esc(stream_state.vec_formats[0].str_value),
                      fn_scan_trace_esc(stream_state.vec_formats[1].str_value))
                : std::format("n={}", stream_state.vec_formats.size()));
        b_ok = false;
      }
    }
  }
  return b_ok ? 0 : 1;
}

auto case_xml_scan_surface() -> int {
  bool b_ok{true};
  const auto fn_row = [&](const ScanRow& srow_source) {
    b_ok = fn_scan_row_ok(srow_source.str_label, srow_source.str_xml,
                          srow_source.b_accept, srow_source.str_trace) &&
           b_ok;
  };
  for (const ScanRow& srow_cur : kArrSurfaceTextRows) {
    fn_row(srow_cur);
  }
  for (const ScanRow& srow_cur : kArrSurfaceAttrRows) {
    fn_row(srow_cur);
  }
  for (const ScanRow& srow_cur : kArrSurfaceRefRows) {
    fn_row(srow_cur);
  }
  for (const ScanRow& srow_cur : kArrSurfaceCommentRows) {
    fn_row(srow_cur);
  }
  for (const ScanRow& srow_cur : kArrSurfaceDeclRows) {
    fn_row(srow_cur);
  }
  for (const ScanRow& srow_cur : kArrSurfacePiRows) {
    fn_row(srow_cur);
  }
  for (const ScanRow& srow_cur : kArrSurfaceMiscRows) {
    fn_row(srow_cur);
  }
  for (const ScanRow& srow_cur : kArrSurfaceAttrSyntaxRows) {
    fn_row(srow_cur);
  }
  for (const ScanRow& srow_cur : kArrSurfaceNameRows) {
    fn_row(srow_cur);
  }
  for (const std::string_view str_bad : kArrSurfaceBadUtf8) {
    const std::string str_bad_s{str_bad};
    b_ok = fn_scan_row_ok("text bad utf8", "<r>a" + str_bad_s + "b</r>",
                          false, "") &&
           b_ok;
    b_ok = fn_scan_row_ok("attr bad utf8", "<r a=\"a" + str_bad_s + "b\"/>",
                          false, "") &&
           b_ok;
  }
  for (std::uint32_t u4_cp{0}; u4_cp <= 0x20; ++u4_cp) {
    const bool b_ok_cp{u4_cp == 0x09 || u4_cp == 0x0A || u4_cp == 0x0D ||
                       u4_cp == 0x20};
    std::string str_cp{};
    str_cp.assign(1, static_cast<char>(u4_cp));
    b_ok = fn_scan_row_ok(std::format("attr raw cp {:#x}", u4_cp),
                          "<r a=\"a" + str_cp + "b\"/>", b_ok_cp,
                          b_ok_cp ? "[r a=\"a b\"/]" : "") &&
           b_ok;
  }
  for (const std::size_t st_len : kArrSurfaceNameLen) {
    std::string str_name{};
    str_name.assign(st_len, 'a');
    b_ok = fn_scan_row_ok("long element name", "<" + str_name + "/>", true,
                          "[" + str_name + "/]") &&
           b_ok;
    b_ok = fn_scan_row_ok("long attr name", "<r " + str_name + "=\"1\"/>",
                          true, "[r " + str_name + "=\"1\"/]") &&
           b_ok;
    b_ok = fn_scan_row_ok(
                 "long name pair", "<" + str_name + "></" + str_name + ">",
                 true, "[" + str_name + "][/" + str_name + "]") &&
           b_ok;
    b_ok = fn_scan_row_ok("long pi target",
                          "<r><?" + str_name + " x?><t/></r>", true,
                          "[r][t/][/r]") &&
           b_ok;
  }
  {
    std::string str_name{};
    str_name.assign(kStSurfaceNameOver, 'a');
    b_ok = fn_scan_row_ok("overlong element name", "<" + str_name + "/>",
                          false, "") &&
           b_ok;
    b_ok = fn_scan_row_ok("overlong attr name", "<r " + str_name + "=\"1\"/>",
                          false, "") &&
           b_ok;
    b_ok = fn_scan_row_ok("overlong pi target",
                          "<r><?" + str_name + " x?><t/></r>", false, "") &&
           b_ok;
  }
  for (const ScanLookup& lookup_cur : kArrSurfaceLookupRows) {
    const std::string str_got{
        fn_scan_lookup(lookup_cur.str_xml, lookup_cur.str_name)};
    if (str_got != lookup_cur.str_want) {
      std::println(std::cerr, "lookup [{}] {} got [{}] want [{}]",
                   lookup_cur.str_xml, lookup_cur.str_name, str_got,
                   lookup_cur.str_want);
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
}

}
