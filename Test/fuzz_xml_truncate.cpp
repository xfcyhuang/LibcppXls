import std;
import cppxls.core;
import cppxls.xlsx;
import cppxls.test.corpus;

#include "xml_fixtures.hpp"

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
using cppxls::test::kArrGateRows;
using cppxls::test::kArrScanAttrRows;
using cppxls::test::kArrScanCdataBad;
using cppxls::test::kArrScanNameBad;
using cppxls::test::kArrScanNameCp;
using cppxls::test::kArrScanNameRows;
using cppxls::test::kArrScanTextRows;
using cppxls::test::kArrSurfaceAttrRows;
using cppxls::test::kArrSurfaceAttrSyntaxRows;
using cppxls::test::kArrSurfaceBadUtf8;
using cppxls::test::kArrSurfaceCommentRows;
using cppxls::test::kArrSurfaceDeclRows;
using cppxls::test::kArrSurfaceLookupRows;
using cppxls::test::kArrSurfaceMiscRows;
using cppxls::test::kArrSurfaceNameLen;
using cppxls::test::kArrSurfaceNameRows;
using cppxls::test::kArrSurfacePiRows;
using cppxls::test::kArrSurfaceRefRows;
using cppxls::test::kArrSurfaceTextRows;
using cppxls::test::kStSurfaceNameOver;
using cppxls::test::kStrConfSheet;
using cppxls::test::kStrConfSst;
using cppxls::test::kStrConfStyles;
using cppxls::test::kStrGateEol;

constexpr std::size_t kStHeadExhaustive{4096};
constexpr std::size_t kStSampledCuts{384};
constexpr std::size_t kStReportMax{20};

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
  ScanOutcome outcome_out{};
  auto res_cur{cppxls::core::xml_open(sp_cut)};
  if (!res_cur) {
    outcome_out.e_code = res_cur.error().e_code;
    return outcome_out;
  }
  XmlCursor& cur_scan{*res_cur};
  std::size_t st_events{0};
  while (true) {
    const auto res_kind{cppxls::core::xml_next(cur_scan)};
    if (!res_kind) {
      outcome_out.e_code = res_kind.error().e_code;
      return outcome_out;
    }
    if (*res_kind == XmlKind::kEnd) {
      return outcome_out;
    }
    if (st_events >= sp_cut.size()) {
      outcome_out.b_stuck = true;
      return outcome_out;
    }
    st_events += 1;
    const auto pick_attr{cppxls::core::xml_attr_pick3(cur_scan, "r", "t", "s")};
    const auto opt_attr{cppxls::core::xml_attr(cur_scan, "t")};
    const auto opt_view{cppxls::core::xml_attr_view(cur_scan, "s")};
    outcome_out.st_sink += cppxls::core::xml_local_name(cur_scan).size();
    outcome_out.st_sink += cppxls::core::xml_value(cur_scan).size();
    outcome_out.st_sink +=
        static_cast<std::size_t>(cppxls::core::xml_depth(cur_scan));
    outcome_out.st_sink +=
        static_cast<std::size_t>(cppxls::core::xml_empty(cur_scan));
    outcome_out.st_sink +=
        static_cast<std::size_t>(cppxls::core::xml_had_error(cur_scan));
    outcome_out.st_sink +=
        pick_attr.opt_a ? pick_attr.opt_a->size() : std::size_t{0};
    outcome_out.st_sink +=
        pick_attr.opt_b ? pick_attr.opt_b->size() : std::size_t{0};
    outcome_out.st_sink +=
        pick_attr.opt_c ? pick_attr.opt_c->size() : std::size_t{0};
    outcome_out.st_sink += opt_attr ? opt_attr->size() : std::size_t{0};
    outcome_out.st_sink += opt_view ? opt_view->size() : std::size_t{0};
  }
}

[[nodiscard]] auto fn_corpus_inputs() -> std::vector<FuzzInput> {
  std::vector<FuzzInput> vec_out{};
  constexpr std::array<std::pair<CorpusShape, std::string_view>, 4>
      arr_shapes{{
          {CorpusShape::kDense, "dense"},
          {CorpusShape::kSst, "sst"},
          {CorpusShape::kSparse, "sparse"},
          {CorpusShape::kRich, "rich"},
      }};
  for (const auto& [e_shape, str_shape] : arr_shapes) {
    const CorpusParams params_cur{
        cppxls::test::corpus_params(e_shape, CorpusScale::kS, true)};
    auto res_zf{cppxls::xlsx::zip_open_owned(
        cppxls::test::make_corpus_xlsx(e_shape, params_cur))};
    if (!res_zf) {
      std::println("fuzz: corpus {} zip open failed: {}", str_shape,
                   res_zf.error().str_message);
      return {};
    }
    for (const cppxls::xlsx::ZipEntry& entry_cur : res_zf->vec_entries) {
      auto res_part{cppxls::xlsx::zip_read(*res_zf, entry_cur)};
      if (!res_part) {
        std::println("fuzz: corpus {} part {} read failed: {}", str_shape,
                     entry_cur.str_name, res_part.error().str_message);
        return {};
      }
      vec_out.push_back(
          FuzzInput{std::string{str_shape} + ":" + entry_cur.str_name,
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
  const auto fn_add_rows = [&fn_add](const auto& arr_rows) {
    for (const ScanRow& srow_cur : arr_rows) {
      fn_add(srow_cur.str_label, srow_cur.str_xml);
    }
  };
  for (const ScanRow& srow_cur : kArrGateRows) {
    fn_add(srow_cur.str_label, srow_cur.str_xml);
  }
  fn_add("gate-eol", kStrGateEol);
  fn_add("conf-sst", kStrConfSst);
  fn_add("conf-styles", kStrConfStyles);
  fn_add("conf-sheet", kStrConfSheet);
  for (const ScanNameCp& namecp_cp : kArrScanNameCp) {
    const std::string str_name{fn_scan_utf8(namecp_cp.u4_cp)};
    fn_add("name-cp-elem-start", "<" + str_name + "/>");
    fn_add("name-cp-elem-char", "<r" + str_name + "/>");
    fn_add("name-cp-attr-start", "<r " + str_name + "=\"1\"/>");
    fn_add("name-cp-attr-char", "<r a" + str_name + "=\"1\"/>");
  }
  for (const std::string_view str_bad : kArrScanNameBad) {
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
  for (const std::string_view str_bad : kArrScanCdataBad) {
    fn_add("cdata-bad-utf8", fn_cdata_doc(str_bad));
  }
  for (const std::uint32_t u4_cp : {0x7F, 0xB7, 0xFDD0, 0xFFFD, 0x10000,
                                    0x10FFFF, 0xFFFE, 0xFFFF, 0x110000}) {
    fn_add("cdata-cp-edge", fn_cdata_doc(fn_scan_utf8(u4_cp)));
  }
  fn_add_rows(kArrScanNameRows);
  fn_add_rows(kArrScanTextRows);
  fn_add_rows(kArrScanAttrRows);
  fn_add_rows(kArrSurfaceTextRows);
  fn_add_rows(kArrSurfaceAttrRows);
  fn_add_rows(kArrSurfaceRefRows);
  fn_add_rows(kArrSurfaceCommentRows);
  fn_add_rows(kArrSurfaceDeclRows);
  fn_add_rows(kArrSurfacePiRows);
  fn_add_rows(kArrSurfaceMiscRows);
  fn_add_rows(kArrSurfaceAttrSyntaxRows);
  fn_add_rows(kArrSurfaceNameRows);
  for (const ScanLookup& lookup_cur : kArrSurfaceLookupRows) {
    fn_add("lookup", lookup_cur.str_xml);
  }
  for (const std::string_view str_bad : kArrSurfaceBadUtf8) {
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
  for (const std::size_t st_len : kArrSurfaceNameLen) {
    std::string str_name{};
    str_name.assign(st_len, 'a');
    fn_add_long_name(str_name);
  }
  std::string str_name{};
  str_name.assign(kStSurfaceNameOver, 'a');
  fn_add_long_name(str_name);
}

}

auto main() -> int {
  std::vector<FuzzInput> vec_inputs{fn_corpus_inputs()};
  if (vec_inputs.empty()) {
    return 1;
  }
  const std::size_t st_corpus_inputs{vec_inputs.size()};
  fn_fixture_inputs(vec_inputs);
  std::size_t st_cuts{0};
  std::size_t st_ok{0};
  std::size_t st_parse{0};
  std::size_t st_bad{0};
  std::size_t st_sink{0};
  std::size_t st_sampled{0};
  for (const FuzzInput& input_cur : vec_inputs) {
    const std::size_t st_size{input_cur.vec_data.size()};
    const std::span sp_full{input_cur.vec_data};
    const std::size_t st_head{std::min(st_size, kStHeadExhaustive)};
    const std::size_t st_stride{st_size > st_head
                                    ? (st_size - st_head) / kStSampledCuts + 1
                                    : std::size_t{1}};
    if (st_size > st_head) {
      st_sampled += 1;
    }
    std::size_t st_cut{0};
    while (true) {
      const ScanOutcome outcome_out{fn_scan_prefix(sp_full.first(st_cut))};
      const bool b_bad{outcome_out.b_stuck ||
                       (outcome_out.e_code != ErrorCode::kOk &&
                        outcome_out.e_code != ErrorCode::kParse)};
      st_cuts += 1;
      st_sink += outcome_out.st_sink;
      if (b_bad) {
        st_bad += 1;
        if (st_bad <= kStReportMax) {
          std::println(std::cerr, "fuzz: {} cut {}/{}: {}", input_cur.str_name,
                       st_cut, st_size,
                       outcome_out.b_stuck
                           ? std::string_view{"no progress"}
                           : cppxls::core::error_text(outcome_out.e_code));
        }
      } else if (outcome_out.e_code == ErrorCode::kOk) {
        st_ok += 1;
      } else {
        st_parse += 1;
      }
      if (st_cut == st_size) {
        if (input_cur.b_full_ok && outcome_out.e_code != ErrorCode::kOk) {
          st_bad += 1;
          if (st_bad <= kStReportMax) {
            std::println(std::cerr, "fuzz: {} untruncated rejected: {}",
                         input_cur.str_name,
                         cppxls::core::error_text(outcome_out.e_code));
          }
        }
        break;
      }
      if (st_cut < st_head) {
        st_cut += 1;
      } else {
        st_cut = std::min(st_cut + st_stride, st_size);
      }
    }
  }
  std::println(
      "xml truncation fuzz: inputs {} (corpus parts {} / fixtures {} / sampled"
      " {}), cuts {}, ok {} / kParse {} / failed {}, accessor sink {}",
      vec_inputs.size(), st_corpus_inputs, vec_inputs.size() - st_corpus_inputs,
      st_sampled, st_cuts, st_ok, st_parse, st_bad, st_sink);
  return st_bad == 0 ? 0 : 1;
}
