import std;

#include "scanner.hpp"
#include "core/xml.hpp"

#include "synth.hpp"
#include "xlsx/reader.hpp"
#include "xlsx/zip.hpp"

#include <libxml/xmlreader.h>

namespace {

using cppxls::test::CorpusParams;
using cppxls::test::CorpusScale;
using cppxls::test::CorpusShape;
using cppxls::test::corpus_params;
using cppxls::test::make_corpus_xlsx;

struct LibXmlDeleter {
  void operator()(xmlTextReaderPtr p_r) const {
    if (p_r != nullptr) {
      xmlFreeTextReader(p_r);
    }
  }
};

using LibXmlReader = std::unique_ptr<xmlTextReader, LibXmlDeleter>;

void fn_quiet_error(void*, const char*, xmlParserSeverities,
                    xmlTextReaderLocatorPtr) {}

auto make_reader(const std::vector<std::byte>& vec_part) -> LibXmlReader {
  LibXmlReader up_r{xmlReaderForMemory(
      reinterpret_cast<const char*>(vec_part.data()),
      static_cast<int>(vec_part.size()), nullptr, nullptr,
      XML_PARSE_NOENT | XML_PARSE_NONET)};
  if (up_r != nullptr) {
    xmlTextReaderSetErrorHandler(up_r.get(), fn_quiet_error, nullptr);
  }
  return up_r;
}

// independent libxml walk -> canonical event stream (depth + all attrs)
auto libxml_events(const std::vector<std::byte>& vec_part, std::string& str_out)
    -> bool {
  str_out.clear();
  LibXmlReader up_r{make_reader(vec_part)};
  if (up_r == nullptr) {
    return false;
  }
  while (true) {
    const int i_res{xmlTextReaderRead(up_r.get())};
    if (i_res != 1) {
      if (i_res == 0 && !str_out.empty()) {
        str_out += "$";
        return true;
      }
      return false;
    }
    const int i_type{xmlTextReaderNodeType(up_r.get())};
    if (i_type == 1) { // element
      const xmlChar* p_name{xmlTextReaderConstLocalName(up_r.get())};
      str_out += "E:";
      str_out += p_name != nullptr
                    ? std::string_view{reinterpret_cast<const char*>(p_name)}
                    : std::string_view{"?"};
      str_out += xmlTextReaderIsEmptyElement(up_r.get()) == 1 ? "!" : "";
      str_out += "@";
      str_out += std::to_string(xmlTextReaderDepth(up_r.get()));
      if (xmlTextReaderMoveToFirstAttribute(up_r.get()) == 1) {
        std::vector<std::pair<std::string, std::string>> vec_attrs;
        do {
          const xmlChar* p_an{xmlTextReaderConstLocalName(up_r.get())};
          const xmlChar* p_av{xmlTextReaderConstValue(up_r.get())};
          vec_attrs.emplace_back(
              p_an != nullptr
                  ? std::string{reinterpret_cast<const char*>(p_an)}
                  : std::string{},
              p_av != nullptr
                  ? std::string{reinterpret_cast<const char*>(p_av)}
                  : std::string{});
        } while (xmlTextReaderMoveToNextAttribute(up_r.get()) == 1);
        xmlTextReaderMoveToElement(up_r.get());
        std::ranges::sort(vec_attrs);
        for (const auto& [str_n, str_v] : vec_attrs) {
          str_out += "|" + str_n + "=" + str_v;
        }
      }
      str_out += "\n";
    } else if (i_type == 15) { // end elem
      const xmlChar* p_name{xmlTextReaderConstLocalName(up_r.get())};
      str_out += "e:";
      str_out += p_name != nullptr
                    ? std::string_view{reinterpret_cast<const char*>(p_name)}
                    : std::string_view{"?"};
      str_out += "@";
      str_out += std::to_string(xmlTextReaderDepth(up_r.get()));
      str_out += "\n";
    } else if (i_type == 3 || i_type == 4 || i_type == 14) { // text-ish
      const xmlChar* p_val{xmlTextReaderConstValue(up_r.get())};
      str_out += "T:";
      str_out += std::to_string(xmlTextReaderDepth(up_r.get()));
      str_out += "[";
      str_out += p_val != nullptr
                    ? std::string_view{reinterpret_cast<const char*>(p_val)}
                    : std::string_view{};
      str_out += "]\n";
    }
    // comments(8)/PI(7)/decl/doctype: skipped, mirrors core::xml fn_kind
  }
}

// scanner -> same canonical form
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
        return str_out.size() > 1;
      case proto::ScanKind::eError:
        return false;
      case proto::ScanKind::eElem: {
        str_out += "E:";
        str_out += ev.str_name;
        str_out += ev.b_empty ? "!" : "";
        str_out += "@";
        str_out += std::to_string(ev.i_depth);
        std::vector<std::pair<std::string, std::string>> vec_attrs;
        for (const auto& pair_a : scan.vec_attrs) {
          vec_attrs.emplace_back(std::string{proto::Scanner::local_of(
                                     pair_a.first)},
                                 pair_a.second);
        }
        std::ranges::sort(vec_attrs);
        for (const auto& [str_n, str_v] : vec_attrs) {
          str_out += "|" + str_n + "=" + str_v;
        }
        str_out += "\n";
        break;
      }
      case proto::ScanKind::eEndElem:
        str_out += "e:";
        str_out += ev.str_name;
        str_out += "@";
        str_out += std::to_string(ev.i_depth);
        str_out += "\n";
        break;
      case proto::ScanKind::eText:
        str_out += "T:";
        str_out += std::to_string(scan.text_depth());
        str_out += "[";
        str_out += ev.str_value;
        str_out += "]\n";
        break;
      case proto::ScanKind::eNone:
        break;
    }
  }
}


// 生产实现（core/xml.hpp）事件流：与 libxml 规范流对拍（属性取 r/t/s 三键）

// 全属性规范流折算为 r/t/s 三键（与 core API 可观测面一致）
auto fn_reduce(const std::string& str_full) -> std::string {
  std::string str_out;
  std::size_t st_pos{0};
  while (st_pos < str_full.size()) {
    const std::size_t kst_nl{str_full.find('\n', st_pos)};
    const std::string str_line{
        str_full.substr(st_pos, kst_nl == std::string::npos
                                    ? std::string::npos
                                    : kst_nl - st_pos)};
    const std::size_t kst_pipe{str_line.find('|')};
    std::string str_head{str_line.substr(0, kst_pipe)};
    if (kst_pipe != std::string::npos) {
      std::size_t st_p{kst_pipe};
      while (st_p < str_line.size()) {
        const std::size_t kst_next{str_line.find('|', st_p + 1)};
        const std::string str_seg{
            str_line.substr(st_p + 1,
                            kst_next == std::string::npos
                                ? std::string::npos
                                : kst_next - st_p - 1)};
        if (str_seg.rfind("r=", 0) == 0 || str_seg.rfind("t=", 0) == 0 ||
            str_seg.rfind("s=", 0) == 0) {
          str_head += "|" + str_seg;
        }
        st_p = kst_next;
      }
    }
    str_out += str_head;
    if (kst_nl == std::string::npos) {
      break;
    }
    str_out += "\n";
    st_pos = kst_nl + 1;
  }
  return str_out;
}

auto core_events(const std::vector<std::byte>& vec_part, std::string& str_out)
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
      return str_out.size() > 1;
    }
    if (*res_kind == cppxls::core::XmlKind::eElem) {
      str_out += "E:";
      str_out += cppxls::core::xml_local_name(*res_cur);
      str_out += cppxls::core::xml_empty(*res_cur) ? "!" : "";
      str_out += "@";
      str_out += std::to_string(cppxls::core::xml_depth(*res_cur));
      const auto pick{
          cppxls::core::xml_attr_pick3(*res_cur, "r", "t", "s")};
      if (pick.opt_a) {
        str_out += "|r=";
        str_out += *pick.opt_a;
      }
      if (pick.opt_b) {
        str_out += "|t=";
        str_out += *pick.opt_b;
      }
      if (pick.opt_c) {
        str_out += "|s=";
        str_out += *pick.opt_c;
      }
      str_out += "\n";
    } else if (*res_kind == cppxls::core::XmlKind::eEndElem) {
      str_out += "e:";
      str_out += cppxls::core::xml_local_name(*res_cur);
      str_out += "@";
      str_out += std::to_string(cppxls::core::xml_depth(*res_cur));
      str_out += "\n";
    } else if (*res_kind == cppxls::core::XmlKind::eText) {
      str_out += "T:";
      str_out += std::to_string(cppxls::core::xml_depth(*res_cur));
      str_out += "[";
      str_out += cppxls::core::xml_value(*res_cur);
      str_out += "]\n";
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

  const std::array<std::pair<const char*, std::string>, 16> karr_fixtures{
      std::pair{"decl+ws", "<?xml version=\"1.0\"?>\n<root>  <a x=\"1\"/> </root>"},
      std::pair{"entities", "<r><t>a&amp;b&lt;c&gt;d&quot;e&apos;f</t></r>"},
      std::pair{"numeric", "<r><t>&#65;&#x42;&#x4E2D;</t></r>"},
      std::pair{"cdata", "<r><t><![CDATA[a<b&c]]></t></r>"},
      std::pair{"comment", "<r><!-- c --><a/><!--d--></r>"},
      std::pair{"empty-pair", "<r><t></t><t/></r>"},
      std::pair{"ns", "<x:worksheet xmlns:x=\"u\"><x:sheetData/></x:worksheet>"},
      std::pair{"ns-attr", "<r xmlns:x=\"u\" x:a=\"1\" a=\"2\"><c/></r>"},
      std::pair{"selfclose-root", "<r/>"},
      std::pair{"selfclose-root-attr", "<r t=\"s\"/>"},
      std::pair{"attr-ent", "<r a=\"q&amp;w\" b='sin\"gle'><c/></r>"},
      std::pair{"ws-text", "<r>\n\t<a/>\n</r>"},
      std::pair{"nested", "<a><b><c/><d><e>x</e></d></b></a>"},
      std::pair{"eol", "<r><t>a\r\nb\rc</t> <t t=\"x\ry\">z</t></r>"},
      std::pair{"pi", "<r><?pi data?><a/></r>"},
      std::pair{"deep", "<a><b><c><d><e><f/></e></d></c></b></a>"},
  };
  for (const auto& [kchr_name, str_xml] : karr_fixtures) {
    std::vector<std::byte> vec_part;
    for (const char ch : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch));
    }
    std::string str_lib;
    std::string str_scan;
    std::string str_core;
    const bool b_lib{libxml_events(vec_part, str_lib)};
    const bool b_scan{scanner_events(vec_part, str_scan)};
    const bool b_core{core_events(vec_part, str_core)};
    if (!b_lib || !b_scan || str_lib != str_scan) {
      std::println("FIXTURE MISMATCH {} (lib={} scan={})", kchr_name, b_lib,
                   b_scan);
      std::println("  lib : {}", str_lib);
      std::println("  scan: {}", str_scan);
      ++i_bad;
    }
    if (b_lib != b_core ||
        (b_core && str_core != fn_reduce(str_lib))) {
      std::println("CORE FIXTURE MISMATCH {} (lib={} core={})", kchr_name,
                   b_lib, b_core);
      std::println("  core: {}", str_core);
      std::println("  lib*: {}", fn_reduce(str_lib));
      ++i_bad;
    }
  }

  // reject-set parity on malformed inputs (gates + truncation fuzz)
  const std::array<std::pair<const char*, std::string>, 11> karr_bad{
      std::pair{"dup-attr", "<r a=\"1\" a=\"2\"/>"},
      std::pair{"doctype", "<!DOCTYPE r [<!ENTITY e \"x\">]><r><t>&e;</t></r>"},
      std::pair{"junk-after-root", "<r/><junk/>"},
      std::pair{"nonws-pre-root", "junk<r/>"},
      std::pair{"undef-entity", "<r><t>&nbsp;</t></r>"},
      std::pair{"mismatch-close", "<r><a></b></r>"},
      std::pair{"orphan-close", "</r>"},
      std::pair{"prefix-mismatch", "<x:r></r>"},
      std::pair{"cdata-close", "<r><t>]]&gt;</t><t>a]]>b</t></r>"},
      std::pair{"bad-name", "<r><a$b/></r>"},
      std::pair{"ctrl-char", "<r><t>a\x01b</t></r>"},
  };
  for (const auto& [kchr_name, str_xml] : karr_bad) {
    std::vector<std::byte> vec_part;
    for (const char ch : str_xml) {
      vec_part.push_back(static_cast<std::byte>(ch));
    }
    std::string str_lib;
    std::string str_scan;
    const bool b_lib{libxml_events(vec_part, str_lib)};
    const bool b_scan{scanner_events(vec_part, str_scan)};
    if (std::string_view{kchr_name} == "doctype") {
      // 有意子集分歧：DOCTYPE（含内部子集）扫描器拒、libxml 收；OOXML
      // 部件规范不携带，ADR 记录
      if (b_lib != true || b_scan != false) {
        std::println("DOCTYPE DIVERGENCE ASSUMPTION BROKEN lib={} scan={}",
                     b_lib, b_scan);
        ++i_bad;
      }
    } else if (b_lib != b_scan) {
      std::println("REJECT-SET DIVERGENCE {}: lib-accept={} scan-accept={}",
                   kchr_name, b_lib, b_scan);
      ++i_bad;
    }
  }

  // truncation fuzz: verdict (accept/reject) must agree at every cut
  std::size_t st_cuts{0};
  std::size_t st_cut_bad{0};
  for (const auto& [kchr_name, str_xml] : karr_fixtures) {
    std::vector<std::byte> vec_full;
    for (const char ch : str_xml) {
      vec_full.push_back(static_cast<std::byte>(ch));
    }
    for (std::size_t st_cut{1}; st_cut <= vec_full.size(); ++st_cut) {
      std::vector<std::byte> vec_part{vec_full.begin(),
                                      vec_full.begin() +
                                          static_cast<ptrdiff_t>(st_cut)};
      std::string str_lib;
      std::string str_scan;
      std::string str_core;
      const bool b_lib{libxml_events(vec_part, str_lib)};
      const bool b_scan{scanner_events(vec_part, str_scan)};
      const bool b_core{core_events(vec_part, str_core)};
      ++st_cuts;
      if (b_lib != b_core) {
        if (st_cut_bad < 8) {
          std::println("CORE CUT DIVERGENCE {} @{}: lib={} core={}",
                       kchr_name, st_cut, b_lib, b_core);
        }
        ++st_cut_bad;
      }
      if (b_lib != b_scan) {
        if (st_cut_bad < 8) {
          std::println("CUT DIVERGENCE {} @{}: lib={} scan={}", kchr_name,
                       st_cut, b_lib, b_scan);
        }
        ++st_cut_bad;
      }
    }
  }
  std::println("fuzz cuts: {} checked, {} divergent", st_cuts, st_cut_bad);

  // corpus parts parity
  std::size_t st_parts{0};
  for (const CorpusShape e_shape :
       {CorpusShape::eDense, CorpusShape::eSst, CorpusShape::eRich,
        CorpusShape::eSparse}) {
    const CorpusParams params{corpus_params(e_shape, CorpusScale::eL, true)};
    auto res_zf{cppxls::xlsx::zip_open_owned(make_corpus_xlsx(e_shape, params))};
    for (const cppxls::xlsx::ZipEntry& entry : res_zf->vec_entries) {
      const auto res_part{cppxls::xlsx::zip_read(*res_zf, entry)};
      std::string str_lib;
      std::string str_scan;
      std::string str_core;
      const bool b_lib{libxml_events(*res_part, str_lib)};
      const bool b_scan{scanner_events(*res_part, str_scan)};
      const bool b_core{core_events(*res_part, str_core)};
      ++st_parts;
      if (!b_lib || !b_scan || str_lib != str_scan) {
        std::println("PART MISMATCH {} (lib={} scan={})", entry.str_name,
                     b_lib, b_scan);
        ++i_bad;
      }
      if (b_lib != b_core ||
          (b_core && str_core != fn_reduce(str_lib))) {
        std::println("CORE PART MISMATCH {}", entry.str_name);
        ++i_bad;
      }
    }
  }
  std::println("fixtures+bad+parts bad={} (parts {})", i_bad, st_parts);

  // bench (unchanged from verdict run)
  const CorpusParams params_d{corpus_params(CorpusShape::eDense,
                                            CorpusScale::eL, true)};
  auto res_zf_d{cppxls::xlsx::zip_open_owned(
      make_corpus_xlsx(CorpusShape::eDense, params_d))};
  const auto res_sheet{
      cppxls::xlsx::zip_read_named(*res_zf_d, "xl/worksheets/sheet1.xml")};
  constexpr int ki_rounds{5};
  double fp_lib{1e30};
  double fp_scan{1e30};
  for (int i_r{0}; i_r < ki_rounds; ++i_r) {
    {
      const double fp_t0{now_ms()};
      std::string str_sink;
      (void)libxml_events(*res_sheet, str_sink);
      const double fp_dt{now_ms() - fp_t0};
      if (fp_dt < fp_lib) {
        fp_lib = fp_dt;
      }
    }
    {
      const double fp_t0{now_ms()};
      std::string str_sink;
      (void)scanner_events(*res_sheet, str_sink);
      const double fp_dt{now_ms() - fp_t0};
      if (fp_dt < fp_scan) {
        fp_scan = fp_dt;
      }
    }
  }
  std::println("[dense L sheet, full canonical walk] libxml {:.1f} ms | scanner {:.1f} ms | {:.2f}x",
               fp_lib, fp_scan, fp_lib / fp_scan);
  if (i_bad == 0 && st_cut_bad == 0) {
    std::println("ALL PARITY OK");
    return 0;
  }
  std::println("PARITY FAIL");
  return 1;
}
