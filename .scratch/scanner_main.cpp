import std;

#include "scanner.hpp"

#include "synth.hpp"
#include "core/xml.hpp"
#include "xlsx/reader.hpp"
#include "xlsx/zip.hpp"

namespace {

using cppxls::test::CorpusParams;
using cppxls::test::CorpusScale;
using cppxls::test::CorpusShape;
using cppxls::test::corpus_params;
using cppxls::test::make_corpus_xlsx;

// canonical event stream from libxml side (core/xml.hpp)
auto libxml_events(const std::vector<std::byte>& vec_part, std::string& str_out)
    -> bool {
  str_out.clear();
  auto res_cur{cppxls::core::xml_open(vec_part)};
  if (!res_cur) {
    return false;
  }
  while (true) {
    const auto res_kind{cppxls::core::xml_next(*res_cur)};
    if (!res_kind) {
      return false;
    }
    if (*res_kind == cppxls::core::XmlKind::eEnd) {
      str_out += "$";
      return true;
    }
    if (*res_kind == cppxls::core::XmlKind::eElem) {
      str_out += "E:";
      str_out += cppxls::core::xml_local_name(*res_cur);
      str_out += cppxls::core::xml_empty(*res_cur) ? "!" : "";
      if (const auto opt_r{cppxls::core::xml_attr_view(*res_cur, "r")}) {
        str_out += "|r=";
        str_out += *opt_r;
      }
      if (const auto opt_t{cppxls::core::xml_attr_view(*res_cur, "t")}) {
        str_out += "|t=";
        str_out += *opt_t;
      }
      str_out += "\n";
    } else if (*res_kind == cppxls::core::XmlKind::eEndElem) {
      str_out += "e:";
      str_out += cppxls::core::xml_local_name(*res_cur);
      str_out += "\n";
    } else if (*res_kind == cppxls::core::XmlKind::eText) {
      str_out += "T:[";
      str_out += cppxls::core::xml_value(*res_cur);
      str_out += "]\n";
    }
  }
}

// canonical event stream from the prototype scanner
auto scanner_events(const std::vector<std::byte>& vec_part,
                    std::string& str_out) -> bool {
  str_out.clear();
  const std::string_view sp{reinterpret_cast<const char*>(vec_part.data()),
                            vec_part.size()};
  proto::Scanner scan{sp};
  while (true) {
    const proto::ScanEvent ev{scan.next()};
    switch (ev.e_kind) {
      case proto::ScanKind::eEnd:
        str_out += "$";
        return true;
      case proto::ScanKind::eError:
        return false;
      case proto::ScanKind::eElem:
        str_out += "E:";
        str_out += ev.str_name;
        str_out += ev.b_empty ? "!" : "";
        if (const auto opt_r{scan.attr("r")}) {
          str_out += "|r=";
          str_out += *opt_r;
        }
        if (const auto opt_t{scan.attr("t")}) {
          str_out += "|t=";
          str_out += *opt_t;
        }
        str_out += "\n";
        break;
      case proto::ScanKind::eEndElem:
        str_out += "e:";
        str_out += ev.str_name;
        str_out += "\n";
        break;
      case proto::ScanKind::eText:
        str_out += "T:[";
        str_out += ev.str_value;
        str_out += "]\n";
        break;
      case proto::ScanKind::eNone:
        break;
    }
  }
}

auto now_ms() -> double {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

}  // namespace

auto main() -> int {
  int i_bad{0};

  // 1) tricky fixtures parity
  const std::array<std::pair<const char*, std::string>, 10> karr_fixtures{
      std::pair{"decl+ws", "<?xml version=\"1.0\"?>\n<root>  <a x=\"1\"/> </root>"},
      std::pair{"entities", "<r><t>a&amp;b&lt;c&gt;d&quot;e&apos;f</t></r>"},
      std::pair{"numeric", "<r><t>&#65;&#x42;&#x4E2D;</t></r>"},
      std::pair{"cdata", "<r><t><![CDATA[a<b&c]]></t></r>"},
      std::pair{"comment", "<r><!-- c --><a/><!--d--></r>"},
      std::pair{"empty-pair", "<r><t></t><t/></r>"},
      std::pair{"ns", "<x:worksheet xmlns:x=\"u\"><x:sheetData/></x:worksheet>"},
      std::pair{"attr-ent", "<r a=\"q&amp;w\" b='sin\"gle'><c/></r>"},
      std::pair{"ws-text", "<r>\n\t<a/>\n</r>"},
      std::pair{"nested", "<a><b><c/><d><e>x</e></d></b></a>"},
  };
  for (const auto& [kchr_name, str_xml] : karr_fixtures) {
    std::vector<std::byte> vec_part;
    for (const char ch : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch));
    }
    std::string str_lib;
    std::string str_scan;
    const bool b_lib{libxml_events(vec_part, str_lib)};
    const bool b_scan{scanner_events(vec_part, str_scan)};
    if (!b_lib || !b_scan || str_lib != str_scan) {
      std::println("FIXTURE MISMATCH {} (lib={} scan={})", kchr_name, b_lib,
                   b_scan);
      if (b_lib) {
        std::println("  lib : {}", str_lib);
      }
      if (b_scan) {
        std::println("  scan: {}", str_scan);
      }
      ++i_bad;
    }
  }
  std::println("fixtures: {} mismatched", i_bad);

  // 2) corpus parts parity (all entries of dense/sst/rich L)
  std::size_t st_parts{0};
  for (const CorpusShape e_shape :
       {CorpusShape::eDense, CorpusShape::eSst, CorpusShape::eRich,
        CorpusShape::eSparse}) {
    const CorpusParams params{corpus_params(e_shape, CorpusScale::eL, true)};
    auto res_zf{cppxls::xlsx::zip_open_owned(make_corpus_xlsx(e_shape, params))};
    if (!res_zf) {
      std::println("corpus open failed");
      return 1;
    }
    for (const cppxls::xlsx::ZipEntry& entry : res_zf->vec_entries) {
      const auto res_part{cppxls::xlsx::zip_read(*res_zf, entry)};
      if (!res_part) {
        return 1;
      }
      std::string str_lib;
      std::string str_scan;
      const bool b_lib{libxml_events(*res_part, str_lib)};
      const bool b_scan{scanner_events(*res_part, str_scan)};
      ++st_parts;
      if (!b_lib || !b_scan || str_lib != str_scan) {
        std::println("PART MISMATCH {} (lib={} scan={} bytes={})",
                     entry.str_name, b_lib, b_scan, res_part->size());
        for (std::size_t st_i{0};
             st_i < str_lib.size() && st_i < str_scan.size(); ++st_i) {
          if (str_lib[st_i] != str_scan[st_i]) {
            std::println("  first diff at {} lib[...{}] scan[...{}]", st_i,
                         str_lib.substr(st_i > 40 ? st_i - 40 : 0, 80),
                         str_scan.substr(st_i > 40 ? st_i - 40 : 0, 80));
            break;
          }
        }
        ++i_bad;
      }
    }
  }
  std::println("corpus parts: {} checked, {} mismatched", st_parts, i_bad);

  // 3) micro-bench on the heavy parts: pure stepping vs representative
  //    workload (attrs on <c>, text on <v>)
  const CorpusParams params_d{corpus_params(CorpusShape::eDense,
                                            CorpusScale::eL, true)};
  auto res_zf_d{cppxls::xlsx::zip_open_owned(
      make_corpus_xlsx(CorpusShape::eDense, params_d))};
  const auto res_sheet{
      cppxls::xlsx::zip_read_named(*res_zf_d, "xl/worksheets/sheet1.xml")};
  const CorpusParams params_s{corpus_params(CorpusShape::eSst,
                                            CorpusScale::eL, true)};
  auto res_zf_s{cppxls::xlsx::zip_open_owned(
      make_corpus_xlsx(CorpusShape::eSst, params_s))};
  const auto res_sst{
      cppxls::xlsx::zip_read_named(*res_zf_s, "xl/sharedStrings.xml")};
  if (!res_sheet || !res_sst) {
    std::println("bench parts missing");
    return 1;
  }

  const auto fn_bench = [&](const char* kchr_label,
                            const std::vector<std::byte>& vec_part) {
    constexpr int ki_rounds{5};
    double fp_lib_step{1e30};
    double fp_scan_step{1e30};
    double fp_lib_work{1e30};
    double fp_scan_work{1e30};
    for (int i_r{0}; i_r < ki_rounds; ++i_r) {
      // libxml stepping
      {
        const double fp_t0{now_ms()};
        auto res_cur{cppxls::core::xml_open(vec_part)};
        std::size_t st_nodes{0};
        while (true) {
          const auto res_kind{cppxls::core::xml_next(*res_cur)};
          if (!res_kind || *res_kind == cppxls::core::XmlKind::eEnd) {
            break;
          }
          ++st_nodes;
        }
        const double fp_dt{now_ms() - fp_t0};
        if (st_nodes > 0 && fp_dt < fp_lib_step) {
          fp_lib_step = fp_dt;
        }
      }
      // scanner stepping
      {
        const double fp_t0{now_ms()};
        const std::string_view sp{
            reinterpret_cast<const char*>(vec_part.data()), vec_part.size()};
        proto::Scanner scan{sp};
        std::size_t st_nodes{0};
        while (true) {
          const proto::ScanEvent ev{scan.next()};
          if (ev.e_kind == proto::ScanKind::eEnd ||
              ev.e_kind == proto::ScanKind::eError) {
            break;
          }
          ++st_nodes;
        }
        const double fp_dt{now_ms() - fp_t0};
        if (st_nodes > 0 && fp_dt < fp_scan_step) {
          fp_scan_step = fp_dt;
        }
      }
      // libxml workload (attrs on c, text on v)
      {
        const double fp_t0{now_ms()};
        auto res_cur{cppxls::core::xml_open(vec_part)};
        std::size_t st_sink{0};
        while (true) {
          const auto res_kind{cppxls::core::xml_next(*res_cur)};
          if (!res_kind || *res_kind == cppxls::core::XmlKind::eEnd) {
            break;
          }
          if (*res_kind == cppxls::core::XmlKind::eElem) {
            const std::string_view str_name{
                cppxls::core::xml_local_name(*res_cur)};
            if (str_name == "c") {
              const auto pick{cppxls::core::xml_attr_pick3(*res_cur, "r", "t",
                                                           "s")};
              st_sink += pick.opt_a.value_or("").size() +
                         pick.opt_b.value_or("").size() +
                         pick.opt_c.value_or("").size();
            } else if (str_name == "v" || str_name == "t") {
              // text consumed on next step in real code; value view here
            }
          } else if (*res_kind == cppxls::core::XmlKind::eText) {
            st_sink += cppxls::core::xml_value(*res_cur).size();
          }
        }
        const double fp_dt{now_ms() - fp_t0};
        if (st_sink > 0 && fp_dt < fp_lib_work) {
          fp_lib_work = fp_dt;
        }
      }
      // scanner workload
      {
        const double fp_t0{now_ms()};
        const std::string_view sp{
            reinterpret_cast<const char*>(vec_part.data()), vec_part.size()};
        proto::Scanner scan{sp};
        std::size_t st_sink{0};
        while (true) {
          const proto::ScanEvent ev{scan.next()};
          if (ev.e_kind == proto::ScanKind::eEnd ||
              ev.e_kind == proto::ScanKind::eError) {
            break;
          }
          if (ev.e_kind == proto::ScanKind::eElem && ev.str_name == "c") {
            st_sink += scan.attr("r").value_or("").size() +
                       scan.attr("t").value_or("").size() +
                       scan.attr("s").value_or("").size();
          } else if (ev.e_kind == proto::ScanKind::eText) {
            st_sink += ev.str_value.size();
          }
        }
        const double fp_dt{now_ms() - fp_t0};
        if (st_sink > 0 && fp_dt < fp_scan_work) {
          fp_scan_work = fp_dt;
        }
      }
    }
    std::println("[{}] {} KB", kchr_label, vec_part.size() / 1024);
    std::println("  step : libxml {:7.1f} ms | scanner {:7.1f} ms | {:.2f}x",
                 fp_lib_step, fp_scan_step, fp_lib_step / fp_scan_step);
    std::println("  work : libxml {:7.1f} ms | scanner {:7.1f} ms | {:.2f}x",
                 fp_lib_work, fp_scan_work, fp_lib_work / fp_scan_work);
  };

  fn_bench("dense L sheet1", *res_sheet);
  fn_bench("sst L sharedStrings", *res_sst);
  std::println("parity bad={} (fixtures+parts)", i_bad);
  return i_bad == 0 ? 0 : 1;
}
