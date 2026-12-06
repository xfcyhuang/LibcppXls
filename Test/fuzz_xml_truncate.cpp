import std;

#include "core/error.hpp"
#include "core/xml.hpp"
#include "synth.hpp"
#include "xml_fixtures.hpp"
#include "xlsx/zip.hpp"

namespace {

using cppxls::core::ErrorCode;
using cppxls::core::XmlCursor;
using cppxls::core::XmlKind;
using cppxls::test::CorpusParams;
using cppxls::test::CorpusScale;
using cppxls::test::CorpusShape;
using cppxls::test::ScanLookup;
using cppxls::test::ScanNameCp;
using cppxls::test::ScanRow;
using cppxls::test::fn_scan_utf8;
using cppxls::test::karr_gate_rows;
using cppxls::test::karr_scan_attr_rows;
using cppxls::test::karr_scan_cdata_bad;
using cppxls::test::karr_scan_name_bad;
using cppxls::test::karr_scan_name_cp;
using cppxls::test::karr_scan_name_rows;
using cppxls::test::karr_scan_text_rows;
using cppxls::test::karr_surface_attr_rows;
using cppxls::test::karr_surface_attr_syntax_rows;
using cppxls::test::karr_surface_bad_utf8;
using cppxls::test::karr_surface_comment_rows;
using cppxls::test::karr_surface_decl_rows;
using cppxls::test::karr_surface_lookup_rows;
using cppxls::test::karr_surface_misc_rows;
using cppxls::test::karr_surface_name_len;
using cppxls::test::karr_surface_name_rows;
using cppxls::test::karr_surface_pi_rows;
using cppxls::test::karr_surface_ref_rows;
using cppxls::test::karr_surface_text_rows;
using cppxls::test::kst_surface_name_over;
using cppxls::test::kstr_conf_sheet;
using cppxls::test::kstr_conf_sst;
using cppxls::test::kstr_conf_styles;
using cppxls::test::kstr_gate_eol;

constexpr std::size_t kStHeadExhaustive{4096};
constexpr std::size_t kstSampledCuts{384};
constexpr std::size_t kstReportMax{20};

struct FuzzInput {
  std::string str_name{};
  std::vector<std::byte> vec_data{};
  bool b_full_ok{false};
};

struct ScanOutcome {
  ErrorCode e_code{ErrorCode::kOk};
  bool b_stuck{false};
  std::size_t st_sink{0};
};

[[nodiscard]] auto fn_bytes(std::string_view str_xml)
    -> std::vector<std::byte> {
  const std::span sp_bytes{std::as_bytes(std::span{str_xml})};
  return std::vector<std::byte>{sp_bytes.begin(), sp_bytes.end()};
}

[[nodiscard]] auto fn_scan_prefix(std::span<const std::byte> sp_cut)
    -> ScanOutcome {
  ScanOutcome out;
  auto res_cur{cppxls::core::xml_open(sp_cut)};
  if (!res_cur) {
    out.e_code = res_cur.error().u1_code;
    return out;
  }
  XmlCursor& cur{*res_cur};
  std::size_t st_events{0};
  while (true) {
    const auto res_kind{cppxls::core::xml_next(cur)};
    if (!res_kind) {
      out.e_code = res_kind.error().u1_code;
      return out;
    }
    if (*res_kind == XmlKind::eEnd) {
      return out;
    }
    if (st_events >= sp_cut.size()) {
      out.b_stuck = true;
      return out;
    }
    st_events += 1;
    const auto pick{cppxls::core::xml_attr_pick3(cur, "r", "t", "s")};
    const auto opt_attr{cppxls::core::xml_attr(cur, "t")};
    const auto opt_view{cppxls::core::xml_attr_view(cur, "s")};
    out.st_sink += cppxls::core::xml_local_name(cur).size();
    out.st_sink += cppxls::core::xml_value(cur).size();
    out.st_sink += static_cast<std::size_t>(cppxls::core::xml_depth(cur));
    out.st_sink += static_cast<std::size_t>(cppxls::core::xml_empty(cur));
    out.st_sink += static_cast<std::size_t>(cppxls::core::xml_had_error(cur));
    out.st_sink += pick.opt_a ? pick.opt_a->size() : std::size_t{0};
    out.st_sink += pick.opt_b ? pick.opt_b->size() : std::size_t{0};
    out.st_sink += pick.opt_c ? pick.opt_c->size() : std::size_t{0};
    out.st_sink += opt_attr ? opt_attr->size() : std::size_t{0};
    out.st_sink += opt_view ? opt_view->size() : std::size_t{0};
  }
}

[[nodiscard]] auto fn_corpus_inputs() -> std::vector<FuzzInput> {
  std::vector<FuzzInput> vec_out;
  constexpr std::array<std::pair<CorpusShape, std::string_view>, 4>
      karr_shapes{{
          {CorpusShape::eDense, "dense"},
          {CorpusShape::eSst, "sst"},
          {CorpusShape::eSparse, "sparse"},
          {CorpusShape::eRich, "rich"},
      }};
  for (const auto& [e_shape, str_shape] : karr_shapes) {
    const CorpusParams params{
        cppxls::test::corpus_params(e_shape, CorpusScale::eS, true)};
    auto res_zf{cppxls::xlsx::zip_open_owned(
        cppxls::test::make_corpus_xlsx(e_shape, params))};
    if (!res_zf) {
      std::println("fuzz: corpus {} zip open failed: {}", str_shape,
                   res_zf.error().str_message);
      return {};
    }
    for (const cppxls::xlsx::ZipEntry& entry : res_zf->vec_entries) {
      auto res_part{cppxls::xlsx::zip_read(*res_zf, entry)};
      if (!res_part) {
        std::println("fuzz: corpus {} part {} read failed: {}", str_shape,
                     entry.str_name, res_part.error().str_message);
        return {};
      }
      vec_out.push_back(FuzzInput{std::string{str_shape} + ":" + entry.str_name,
                                  std::move(*res_part), true});
    }
  }
  return vec_out;
}

auto fn_fixture_inputs(std::vector<FuzzInput>& vec_out) -> void {
  const auto fn_add = [&vec_out](std::string_view str_label,
                                 std::string_view str_xml) {
    vec_out.push_back(
        FuzzInput{std::string{str_label}, fn_bytes(str_xml), false});
  };
  const auto fn_add_rows = [&fn_add](const auto& vec_rows) {
    for (const ScanRow& row : vec_rows) {
      fn_add(row.str_label, row.str_xml);
    }
  };
  for (const ScanRow& row : karr_gate_rows) {
    fn_add(row.str_label, row.str_xml);
  }
  fn_add("gate-eol", kstr_gate_eol);
  fn_add("conf-sst", kstr_conf_sst);
  fn_add("conf-styles", kstr_conf_styles);
  fn_add("conf-sheet", kstr_conf_sheet);
  for (const ScanNameCp& cp : karr_scan_name_cp) {
    const std::string str_name{fn_scan_utf8(cp.u4_cp)};
    fn_add("name-cp-elem-start", "<" + str_name + "/>");
    fn_add("name-cp-elem-char", "<r" + str_name + "/>");
    fn_add("name-cp-attr-start", "<r " + str_name + "=\"1\"/>");
    fn_add("name-cp-attr-char", "<r a" + str_name + "=\"1\"/>");
  }
  for (const std::string_view str_bad : karr_scan_name_bad) {
    const std::string str_bad_s{str_bad};
    fn_add("name-bad-utf8-elem", "<" + str_bad_s + "/>");
    fn_add("name-bad-utf8-attr", "<r " + str_bad_s + "=\"1\"/>");
  }
  const auto fn_cdata_doc = [](std::string_view str_mid) {
    return "<r><![CDATA[a" + std::string{str_mid} + "b]]></r>";
  };
  for (std::uint32_t u4_cp{0}; u4_cp <= 0x20; ++u4_cp) {
    fn_add("cdata-cp", fn_cdata_doc(fn_scan_utf8(u4_cp)));
  }
  for (const std::string_view str_bad : karr_scan_cdata_bad) {
    fn_add("cdata-bad-utf8", fn_cdata_doc(str_bad));
  }
  for (const std::uint32_t ku4_cp :
       {0x7F, 0xB7, 0xFDD0, 0xFFFD, 0x10000, 0x10FFFF, 0xFFFE, 0xFFFF,
        0x110000}) {
    fn_add("cdata-cp-edge", fn_cdata_doc(fn_scan_utf8(ku4_cp)));
  }
  fn_add_rows(karr_scan_name_rows);
  fn_add_rows(karr_scan_text_rows);
  fn_add_rows(karr_scan_attr_rows);
  fn_add_rows(karr_surface_text_rows);
  fn_add_rows(karr_surface_attr_rows);
  fn_add_rows(karr_surface_ref_rows);
  fn_add_rows(karr_surface_comment_rows);
  fn_add_rows(karr_surface_decl_rows);
  fn_add_rows(karr_surface_pi_rows);
  fn_add_rows(karr_surface_misc_rows);
  fn_add_rows(karr_surface_attr_syntax_rows);
  fn_add_rows(karr_surface_name_rows);
  for (const ScanLookup& look : karr_surface_lookup_rows) {
    fn_add("lookup", look.str_xml);
  }
  for (const std::string_view str_bad : karr_surface_bad_utf8) {
    const std::string str_bad_s{str_bad};
    fn_add("text-bad-utf8", "<r>a" + str_bad_s + "b</r>");
    fn_add("attr-bad-utf8", "<r a=\"a" + str_bad_s + "b\"/>");
  }
  for (std::uint32_t u4_cp{0}; u4_cp <= 0x20; ++u4_cp) {
    std::string str_cp{};
    str_cp.assign(1, static_cast<char>(u4_cp));
    fn_add("attr-raw-cp", "<r a=\"a" + str_cp + "b\"/>");
  }
  const auto fn_add_long_name = [&fn_add](const std::string& str_name) {
    fn_add("long-name-elem", "<" + str_name + "/>");
    fn_add("long-name-attr", "<r " + str_name + "=\"1\"/>");
    fn_add("long-name-pair", "<" + str_name + "></" + str_name + ">");
    fn_add("long-name-pi", "<r><?" + str_name + " x?><t/></r>");
  };
  for (const std::size_t kst_len : karr_surface_name_len) {
    std::string str_name{};
    str_name.assign(kst_len, 'a');
    fn_add_long_name(str_name);
  }
  std::string str_name{};
  str_name.assign(kst_surface_name_over, 'a');
  fn_add_long_name(str_name);
}

}

auto main() -> int {
  std::vector<FuzzInput> vec_inputs{fn_corpus_inputs()};
  if (vec_inputs.empty()) {
    return 1;
  }
  const std::size_t kst_corpus_inputs{vec_inputs.size()};
  fn_fixture_inputs(vec_inputs);
  std::size_t st_cuts{0};
  std::size_t st_ok{0};
  std::size_t st_parse{0};
  std::size_t st_bad{0};
  std::size_t st_sink{0};
  std::size_t st_sampled{0};
  for (const FuzzInput& in : vec_inputs) {
    const std::size_t kst_size{in.vec_data.size()};
    const std::span sp_full{in.vec_data};
    const std::size_t kst_head{std::min(kst_size, kStHeadExhaustive)};
    const std::size_t kst_stride{
        kst_size > kst_head ? (kst_size - kst_head) / kstSampledCuts + 1
                            : std::size_t{1}};
    if (kst_size > kst_head) {
      st_sampled += 1;
    }
    std::size_t st_cut{0};
    while (true) {
      const ScanOutcome out{fn_scan_prefix(sp_full.first(st_cut))};
      const bool b_bad{out.b_stuck ||
                       (out.e_code != ErrorCode::kOk &&
                        out.e_code != ErrorCode::kParse)};
      st_cuts += 1;
      st_sink += out.st_sink;
      if (b_bad) {
        st_bad += 1;
        if (st_bad <= kstReportMax) {
          std::println(std::cerr, "fuzz: {} cut {}/{}: {}", in.str_name,
                       st_cut, kst_size,
                       out.b_stuck ? std::string_view{"no progress"}
                                   : cppxls::core::to_string(out.e_code));
        }
      } else if (out.e_code == ErrorCode::kOk) {
        st_ok += 1;
      } else {
        st_parse += 1;
      }
      if (st_cut == kst_size) {
        if (in.b_full_ok && out.e_code != ErrorCode::kOk) {
          st_bad += 1;
          if (st_bad <= kstReportMax) {
            std::println(std::cerr, "fuzz: {} untruncated rejected: {}",
                         in.str_name, cppxls::core::to_string(out.e_code));
          }
        }
        break;
      }
      if (st_cut < kst_head) {
        st_cut += 1;
      } else {
        st_cut = std::min(st_cut + kst_stride, kst_size);
      }
    }
  }
  std::println(
      "xml truncation fuzz: inputs {} (corpus parts {} / fixtures {} / sampled"
      " {}), cuts {}, ok {} / kParse {} / failed {}, accessor sink {}",
      vec_inputs.size(), kst_corpus_inputs,
      vec_inputs.size() - kst_corpus_inputs, st_sampled, st_cuts, st_ok,
      st_parse, st_bad, st_sink);
  return st_bad == 0 ? 0 : 1;
}
