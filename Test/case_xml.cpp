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
  XlsxSpec spec{};
  spec.str_sst =
      "<si><t>" + fn_nesting_text(st_depth - kStSstTextDepth) + "</t></si>";
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c></row></sheetData>";
  return spec;
}

[[nodiscard]] auto fn_nesting_spec_sheet(std::size_t st_depth) -> XlsxSpec {
  XlsxSpec spec{};
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is>" +
      fn_nesting_text(st_depth - kStSheetIsDepth) + "</is></c></row></sheetData>";
  return spec;
}

[[nodiscard]] auto fn_nesting_spec_sheet_skipped(std::size_t st_depth)
    -> XlsxSpec {
  XlsxSpec spec{};
  spec.str_sheet1 =
      "<sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><junk>" +
      fn_nesting_text(st_depth - kStSheetIsDepth) +
      "</junk><is><t>ab</t></is></c></row></sheetData>";
  return spec;
}

[[nodiscard]] auto fn_nesting_probe_scan(std::size_t st_depth)
    -> NestingProbe {
  NestingProbe probe{};
  const std::string str_xml{"<r>" + fn_nesting_text(st_depth - 1) + "</r>"};
  std::vector<std::byte> vec_part{};
  for (const char ch : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch));
  }
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    probe.e_code = res_cur.error().u1_code;
    return probe;
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      probe.e_code = res_kind.error().u1_code;
      return probe;
    }
    if (*res_kind == cppxls::core::XmlKind::eEnd) {
      return probe;
    }
    if (*res_kind == cppxls::core::XmlKind::eText) {
      probe.str_text.append(cppxls::core::xml_value(*res_cur));
    }
  }
}

[[nodiscard]] auto fn_nesting_probe_full(const XlsxSpec& spec,
                                         cppxls::core::OpenMode e_mode)
    -> NestingProbe {
  NestingProbe probe{};
  auto res{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec), e_mode)};
  if (!res) {
    probe.e_code = res.error().u1_code;
    return probe;
  }
  const auto res_ws{cppxls::xlsx::parse_xlsx_worksheet(*res, 0)};
  if (!res_ws) {
    probe.e_code = res_ws.error().u1_code;
    return probe;
  }
  const cppxls::core::Cell* p_a1{sheet_cell(*res_ws, 0, 0)};
  if (p_a1 != nullptr) {
    probe.str_text = cppxls::core::cell_text(*res, *p_a1).str_value;
  }
  return probe;
}

[[nodiscard]] auto fn_nesting_probe_seq(const XlsxSpec& spec)
    -> NestingProbe {
  NestingProbe probe{};
  auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
  if (!res) {
    probe.e_code = res.error().u1_code;
    return probe;
  }
  const auto res_sheet{cppxls::xlsx::seq_sheet_next(*res)};
  if (!res_sheet) {
    probe.e_code = res_sheet.error().u1_code;
    return probe;
  }
  if (*res_sheet) {
    const auto res_cell{cppxls::xlsx::seq_cell_next(*res)};
    if (!res_cell) {
      probe.e_code = res_cell.error().u1_code;
      return probe;
    }
    if (*res_cell) {
      probe.str_text.assign((*res_cell)->str_text);
    }
  }
  return probe;
}

[[nodiscard]] auto fn_nesting_check(std::string_view str_what,
                                    const NestingProbe& probe,
                                    cppxls::core::ErrorCode e_want) -> bool {
  if (probe.e_code != e_want) {
    std::println(std::cerr, "{}: code {} want {}", str_what,
                 cppxls::core::error_text(probe.e_code),
                 cppxls::core::error_text(e_want));
    return false;
  }
  if (probe.e_code == cppxls::core::ErrorCode::kOk &&
      probe.str_text != "ab") {
    std::println(std::cerr, "{}: text wrong: [{}]", str_what, probe.str_text);
    return false;
  }
  return true;
}

struct ScanTrace {
  cppxls::core::ErrorCode e_code{cppxls::core::ErrorCode::kOk};
  std::string str_trace{};
};

[[nodiscard]] auto fn_scan_trace(std::string_view str_xml) -> ScanTrace {
  std::vector<std::byte> vec_part;
  for (const char ch : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch));
  }
  ScanTrace trace;
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    trace.e_code = res_cur.error().u1_code;
    return trace;
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      trace.e_code = res_kind.error().u1_code;
      return trace;
    }
    if (*res_kind == cppxls::core::XmlKind::eEnd) {
      return trace;
    }
    if (*res_kind == cppxls::core::XmlKind::eElem) {
      trace.str_trace += '[';
      trace.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_local_name(*res_cur));
      for (const auto& pair_a : res_cur->vec_attrs) {
        trace.str_trace += ' ';
        trace.str_trace += fn_scan_trace_esc(pair_a.first);
        trace.str_trace += "=\"";
        trace.str_trace += fn_scan_trace_esc(pair_a.second);
        trace.str_trace += '"';
      }
      trace.str_trace += cppxls::core::xml_empty(*res_cur) ? "/]" : "]";
      continue;
    }
    if (*res_kind == cppxls::core::XmlKind::eEndElem) {
      trace.str_trace += "[/";
      trace.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_local_name(*res_cur));
      trace.str_trace += ']';
      continue;
    }
    if (*res_kind == cppxls::core::XmlKind::eText) {
      trace.str_trace += '{';
      trace.str_trace +=
          fn_scan_trace_esc(cppxls::core::xml_value(*res_cur));
      trace.str_trace += '}';
    }
  }
}

[[nodiscard]] auto fn_scan_row_ok(std::string_view str_what,
                                  std::string_view str_xml, bool b_accept,
                                  std::string_view str_want) -> bool {
  const ScanTrace trace{fn_scan_trace(str_xml)};
  if (!b_accept) {
    if (trace.e_code == cppxls::core::ErrorCode::kOk) {
      std::println(std::cerr, "{}: accepted, want kParse: [{}]", str_what,
                   trace.str_trace);
      return false;
    }
    if (trace.e_code != cppxls::core::ErrorCode::kParse) {
      std::println(std::cerr, "{}: code {} want {}", str_what,
                   cppxls::core::error_text(trace.e_code),
                   cppxls::core::error_text(cppxls::core::ErrorCode::kParse));
      return false;
    }
    return true;
  }
  if (trace.e_code != cppxls::core::ErrorCode::kOk ||
      trace.str_trace != str_want) {
    std::println(std::cerr, "{}: code {} trace [{}] want [{}]", str_what,
                 cppxls::core::error_text(trace.e_code), trace.str_trace,
                 str_want);
    return false;
  }
  return true;
}

[[nodiscard]] auto fn_scan_lookup(std::string_view str_xml,
                                  std::string_view str_name) -> std::string {
  std::vector<std::byte> vec_part{};
  for (const char ch : str_xml) {
    vec_part.push_back(static_cast<std::byte>(ch));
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
    if (*res_kind == cppxls::core::XmlKind::eElem) {
      const auto opt_v{cppxls::core::xml_attr(*res_cur, str_name)};
      return opt_v ? fn_scan_trace_esc(*opt_v) : std::string{"<none>"};
    }
    if (*res_kind == cppxls::core::XmlKind::eEnd) {
      return "<none>";
    }
  }
}

}

auto case_xml_scan_gates() -> int {
  const auto fn_drain = [](std::string_view str_xml) {
    std::vector<std::byte> vec_part;
    for (const char ch : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch));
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
      if (*res_kind == cppxls::core::XmlKind::eEnd) {
        return std::optional{*res_kind};
      }
    }
  };
  for (const ScanRow& row : karr_gate_rows) {
    const std::optional<cppxls::core::XmlKind> o_end{fn_drain(row.str_xml)};
    if (row.b_accept != o_end.has_value()) {
      std::println("gate {} accept={} got-end={}", row.str_label, row.b_accept,
                   o_end.has_value());
      return 1;
    }
  }
  {
    const std::string str_xml{kstr_gate_eol};
    std::vector<std::byte> vec_part;
    for (const char ch : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch));
    }
    auto res_cur{cppxls::core::xml_open(vec_part)};
    if (!res_cur) {
      return 1;
    }
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind || *res_kind != cppxls::core::XmlKind::eElem) {
      return 1;
    }
    const auto opt_t{cppxls::core::xml_attr_view(*res_cur, "t")};
    if (!opt_t || *opt_t != "x y") {
      std::println("attr ws fold wrong: [{}]", opt_t ? *opt_t : "?");
      return 1;
    }
    const auto res_text{cppxls::core::xml_next(*res_cur)};
    if (!res_text || *res_text != cppxls::core::XmlKind::eText ||
        cppxls::core::xml_value(*res_cur) != "a\nb\nc") {
      std::println("text eol norm wrong: [{}]",
                   std::string{cppxls::core::xml_value(*res_cur)});
      return 1;
    }
  }
  return 0;
}

auto case_xml_depth_limit() -> int {
  constexpr std::array<std::size_t, 3> karr_depth{256, 257, kStNestingDeep};
  constexpr std::array<cppxls::core::ErrorCode, 3> karr_want{
      cppxls::core::ErrorCode::kOk, cppxls::core::ErrorCode::kParse,
      cppxls::core::ErrorCode::kParse};
  constexpr std::array<cppxls::core::OpenMode, 2> karr_modes{
      cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead};
  bool b_ok{true};
  for (std::size_t st_d{0}; st_d < karr_depth.size(); ++st_d) {
    const std::size_t kst_depth{karr_depth[st_d]};
    const cppxls::core::ErrorCode ke_want{karr_want[st_d]};
    b_ok = fn_nesting_check(std::format("scanner depth {}", kst_depth),
                            fn_nesting_probe_scan(kst_depth), ke_want) &&
           b_ok;
    for (const cppxls::core::OpenMode e_mode : karr_modes) {
      const std::string_view kstr_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      b_ok = fn_nesting_check(
                 std::format("full sst depth {} mode {}", kst_depth, kstr_mode),
                 fn_nesting_probe_full(fn_nesting_spec_sst(kst_depth), e_mode),
                 ke_want) &&
             b_ok;
    }
    b_ok = fn_nesting_check(
               std::format("full sheet depth {}", kst_depth),
               fn_nesting_probe_full(fn_nesting_spec_sheet(kst_depth),
                                     cppxls::core::OpenMode::eFull),
               ke_want) &&
           b_ok;
    b_ok = fn_nesting_check(
               std::format("full sheet skipped subtree depth {}", kst_depth),
               fn_nesting_probe_full(fn_nesting_spec_sheet_skipped(kst_depth),
                                     cppxls::core::OpenMode::eFull),
               ke_want) &&
           b_ok;
    b_ok = fn_nesting_check(std::format("seq sst depth {}", kst_depth),
                            fn_nesting_probe_seq(fn_nesting_spec_sst(kst_depth)),
                            ke_want) &&
           b_ok;
    b_ok = fn_nesting_check(
               std::format("seq sheet depth {}", kst_depth),
               fn_nesting_probe_seq(fn_nesting_spec_sheet(kst_depth)),
               ke_want) &&
           b_ok;
    b_ok = fn_nesting_check(
               std::format("seq sheet skipped subtree depth {}", kst_depth),
               fn_nesting_probe_seq(fn_nesting_spec_sheet_skipped(kst_depth)),
               ke_want) &&
           b_ok;
  }
  return b_ok ? 0 : 1;
}

auto case_xml_scan_conformance() -> int {
  const auto fn_row = [&](std::string_view str_what, std::string_view str_xml,
                         bool b_accept, std::string_view str_want) -> bool {
    const ScanTrace trace{fn_scan_trace(str_xml)};
    if (!b_accept) {
      if (trace.e_code == cppxls::core::ErrorCode::kOk) {
        std::println(std::cerr, "{}: accepted, want kParse: [{}]", str_what,
                     trace.str_trace);
        return false;
      }
      if (trace.e_code != cppxls::core::ErrorCode::kParse) {
        std::println(std::cerr, "{}: code {} want {}", str_what,
                     cppxls::core::error_text(trace.e_code),
                     cppxls::core::error_text(cppxls::core::ErrorCode::kParse));
        return false;
      }
      return true;
    }
    if (trace.e_code != cppxls::core::ErrorCode::kOk ||
        trace.str_trace != str_want) {
      std::println(std::cerr, "{}: code {} trace [{}] want [{}]", str_what,
                   cppxls::core::error_text(trace.e_code), trace.str_trace,
                   str_want);
      return false;
    }
    return true;
  };
  bool b_ok{true};
  for (const ScanNameCp& cp : karr_scan_name_cp) {
    const std::string str_name{fn_scan_utf8(cp.u4_cp)};
    const std::string str_esc{fn_scan_trace_esc(str_name)};
    const std::string str_elem{"<" + str_name + "/>"};
    const std::string str_elem_char{"<r" + str_name + "/>"};
    const std::string str_attr{"<r " + str_name + "=\"1\"/>"};
    const std::string str_attr_char{"<r a" + str_name + "=\"1\"/>"};
    b_ok = fn_row(std::format("name cp {:#x} element start", cp.u4_cp),
                  str_elem, cp.b_start, "[" + str_esc + "/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} element char", cp.u4_cp),
                  str_elem_char, cp.b_char, "[r" + str_esc + "/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} attr start", cp.u4_cp), str_attr,
                  cp.b_start, "[r " + str_esc + "=\"1\"/]") &&
           b_ok;
    b_ok = fn_row(std::format("name cp {:#x} attr char", cp.u4_cp),
                  str_attr_char, cp.b_char, "[r a" + str_esc + "=\"1\"/]") &&
           b_ok;
  }
  for (const ScanRow& row : karr_scan_name_rows) {
    b_ok = fn_row(row.str_label, row.str_xml, row.b_accept, row.str_trace) &&
           b_ok;
  }
  for (const std::string_view str_bad : karr_scan_name_bad) {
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
    std::string str_want;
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
  for (const std::string_view str_bad : karr_scan_cdata_bad) {
    b_ok = fn_row("cdata bad utf8", fn_cdata_doc(str_bad), false, "") && b_ok;
  }
  for (const std::uint32_t ku4_cp :
       {0x7F, 0xB7, 0xFDD0, 0xFFFD, 0x10000, 0x10FFFF}) {
    const std::string str_mid{fn_scan_utf8(ku4_cp)};
    b_ok = fn_row(std::format("cdata cp {:#x}", ku4_cp), fn_cdata_doc(str_mid),
                  true, "[r]{a" + fn_scan_trace_esc(str_mid) + "b}[/r]") &&
           b_ok;
  }
  for (const std::uint32_t ku4_cp : {0xFFFE, 0xFFFF, 0x110000}) {
    b_ok = fn_row(std::format("cdata cp {:#x}", ku4_cp),
                  fn_cdata_doc(fn_scan_utf8(ku4_cp)), false, "") &&
           b_ok;
  }
  for (const ScanRow& row : karr_scan_text_rows) {
    b_ok = fn_row(row.str_label, row.str_xml, row.b_accept, row.str_trace) &&
           b_ok;
  }
  for (const ScanRow& row : karr_scan_attr_rows) {
    b_ok = fn_row(row.str_label, row.str_xml, row.b_accept, row.str_trace) &&
           b_ok;
  }
  {
    XlsxSpec spec;
    spec.str_sst = kstr_conf_sst;
    spec.str_styles = kstr_conf_styles;
    spec.str_sheet1 = kstr_conf_sheet;
    constexpr std::array<cppxls::core::OpenMode, 2> karr_modes{
        cppxls::core::OpenMode::eFull, cppxls::core::OpenMode::eFastRead};
    for (const cppxls::core::OpenMode e_mode : karr_modes) {
      const std::string_view str_mode{
          e_mode == cppxls::core::OpenMode::eFull ? "full" : "fast"};
      auto res{cppxls::xlsx::open_xlsx_owned(make_xlsx(spec), e_mode)};
      if (!res) {
        std::println(std::cerr, "full mode {} open failed: {}", str_mode,
                     res.error().str_message);
        b_ok = false;
        continue;
      }
      if (res->vec_sst.size() != 2 || res->vec_sst[0] != "a\rb" ||
          res->vec_sst[1] != "c\nd") {
        std::println(
            std::cerr, "full mode {} sst wrong: {}", str_mode,
            res->vec_sst.size() == 2
                ? std::format("[{}] [{}]", fn_scan_trace_esc(res->vec_sst[0]),
                              fn_scan_trace_esc(res->vec_sst[1]))
                : std::format("n={}", res->vec_sst.size()));
        b_ok = false;
      }
      if (res->vec_formats.size() != 2 ||
          res->vec_formats[0].str_value != "a b" ||
          res->vec_formats[1].str_value != "c\rd") {
        std::println(
            std::cerr, "full mode {} formats wrong: {}", str_mode,
            res->vec_formats.size() == 2
                ? std::format("[{}] [{}]",
                              fn_scan_trace_esc(res->vec_formats[0].str_value),
                              fn_scan_trace_esc(res->vec_formats[1].str_value))
                : std::format("n={}", res->vec_formats.size()));
        b_ok = false;
      }
    }
    auto res{cppxls::xlsx::seq_open_owned(make_xlsx(spec), {})};
    if (!res) {
      std::println(std::cerr, "seq open failed: {}", res.error().str_message);
      b_ok = false;
    } else {
      cppxls::xlsx::SeqStream& stream{*res};
      const auto res_sheet{cppxls::xlsx::seq_sheet_next(stream)};
      const auto c1{cppxls::xlsx::seq_cell_next(stream)};
      const auto c2{cppxls::xlsx::seq_cell_next(stream)};
      const auto fn_cell = [&](const auto& res_cell) -> std::string {
        return res_cell && *res_cell ? fn_scan_trace_esc((*res_cell)->str_text)
                                     : std::string{"-"};
      };
      if (!res_sheet || !c1 || !*c1 || (*c1)->str_text != "a\rb" || !c2 ||
          !*c2 || (*c2)->str_text != "c\nd") {
        std::println(std::cerr, "seq sst wrong: [{}] [{}]", fn_cell(c1),
                     fn_cell(c2));
        b_ok = false;
      }
      if (stream.vec_formats.size() != 2 ||
          stream.vec_formats[0].str_value != "a b" ||
          stream.vec_formats[1].str_value != "c\rd") {
        std::println(
            std::cerr, "seq formats wrong: {}",
            stream.vec_formats.size() == 2
                ? std::format(
                      "[{}] [{}]",
                      fn_scan_trace_esc(stream.vec_formats[0].str_value),
                      fn_scan_trace_esc(stream.vec_formats[1].str_value))
                : std::format("n={}", stream.vec_formats.size()));
        b_ok = false;
      }
    }
  }
  return b_ok ? 0 : 1;
}

auto case_xml_scan_surface() -> int {
  bool b_ok{true};
  const auto fn_row = [&](const ScanRow& row) {
    b_ok = fn_scan_row_ok(row.str_label, row.str_xml, row.b_accept,
                          row.str_trace) &&
           b_ok;
  };
  for (const ScanRow& row : karr_surface_text_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_attr_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_ref_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_comment_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_decl_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_pi_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_misc_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_attr_syntax_rows) {
    fn_row(row);
  }
  for (const ScanRow& row : karr_surface_name_rows) {
    fn_row(row);
  }
  for (const std::string_view str_bad : karr_surface_bad_utf8) {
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
  for (const std::size_t kst_len : karr_surface_name_len) {
    std::string str_name{};
    str_name.assign(kst_len, 'a');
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
    str_name.assign(kst_surface_name_over, 'a');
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
  for (const ScanLookup& look : karr_surface_lookup_rows) {
    const std::string str_got{fn_scan_lookup(look.str_xml, look.str_name)};
    if (str_got != look.str_want) {
      std::println(std::cerr, "lookup [{}] {} got [{}] want [{}]", look.str_xml,
                   look.str_name, str_got, look.str_want);
      b_ok = false;
    }
  }
  return b_ok ? 0 : 1;
}

}
