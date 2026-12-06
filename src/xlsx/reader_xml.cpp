module cppxls.xlsx;

import std;
import cppxls.core;

namespace cppxls::xlsx {

namespace {

[[nodiscard]] auto fn_zip_part(const ZipFile& zf, std::string_view str_name)
    -> const ZipEntry* {
  if (const ZipEntry* p_exact{zip_find(zf, str_name)}) {
    return p_exact;
  }
  std::string str_lower;
  str_lower.reserve(str_name.size());
  for (const char ch : str_name) {
    str_lower.push_back(ch >= 'A' && ch <= 'Z'
                            ? static_cast<char>(ch - 'A' + 'a')
                            : ch);
  }
  for (std::size_t st_i{0}; st_i < zf.vec_entries.size(); ++st_i) {
    if (zf.vec_lower[st_i] == str_lower) {
      return &zf.vec_entries[st_i];
    }
  }
  return nullptr;
}

}

[[nodiscard]] auto fn_fail(core::ErrorCode e_code, std::string_view str_msg)
    -> std::unexpected<core::Error> {
  return core::fail(e_code, str_msg);
}

[[nodiscard]] auto fn_skip_subtree(core::XmlCursor& cur)
    -> core::Result<void> {
  if (core::xml_empty(cur)) {
    return {};
  }
  const int i_depth{core::xml_depth(cur)};
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_kind == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      return {};
    }
  }
}

[[nodiscard]] auto fn_read_text(core::XmlCursor& cur)
    -> core::Result<std::string> {
  if (core::xml_depth(cur) >= core::kiXmlDepthMax) {
    return fn_fail(core::ErrorCode::kParse, "xlsx: xml nesting too deep");
  }
  std::string str_out;
  if (core::xml_empty(cur)) {
    return str_out;
  }
  const int i_depth{core::xml_depth(cur)};
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: unexpected end");
    }
    if (*res_kind == core::XmlKind::eEndElem &&
        core::xml_depth(cur) <= i_depth) {
      return str_out;
    }
    if (*res_kind == core::XmlKind::eText) {
      if (str_out.empty()) {
        str_out.reserve(core::xml_value(cur).size());
      }
      str_out.append(core::xml_value(cur));
    } else if (*res_kind == core::XmlKind::eElem) {
      if (core::xml_local_name(cur) == "rPh") {
        if (const auto res_skip{fn_skip_subtree(cur)}; !res_skip) {
          return std::unexpected{res_skip.error()};
        }
        continue;
      }
      const auto res_in{fn_read_text(cur)};
      if (!res_in) {
        return std::unexpected{res_in.error()};
      }
      str_out.append(*res_in);
    }
  }
}

auto fn_attr_u32(const core::XmlCursor& cur, std::string_view str_name,
                 std::optional<std::uint32_t>& opt_out) -> void {
  const auto opt_val{core::xml_attr(cur, str_name)};
  if (!opt_val) {
    return;
  }
  std::uint32_t u4_val{0};
  const auto res_num{
      std::from_chars(opt_val->data(), std::to_address(opt_val->end()),
                      u4_val)};
  if (res_num.ec == std::errc{} &&
      res_num.ptr == std::to_address(opt_val->end())) {
    opt_out = u4_val;
  }
}

auto fn_attr_fp(const core::XmlCursor& cur, std::string_view str_name,
                std::optional<double>& opt_out) -> void {
  const auto opt_val{core::xml_attr(cur, str_name)};
  if (!opt_val) {
    return;
  }
  double fp_val{0.0};
  const auto res_num{
      std::from_chars(opt_val->data(), std::to_address(opt_val->end()),
                      fp_val)};
  if (res_num.ec == std::errc{} &&
      res_num.ptr == std::to_address(opt_val->end())) {
    opt_out = fp_val;
  }
}

[[nodiscard]] auto fn_read_part(const ZipFile& zf, std::string_view str_name)
    -> core::Result<std::vector<std::byte>> {
  const ZipEntry* p_entry{fn_zip_part(zf, str_name)};
  if (p_entry == nullptr) {
    return fn_fail(core::ErrorCode::kStreamNotFound,
                   "xlsx: part not found: " + std::string{str_name});
  }
  return zip_read(zf, *p_entry);
}

[[nodiscard]] auto fn_root(core::XmlCursor& cur) -> core::Result<void> {
  while (true) {
    const auto res_kind{core::xml_next(cur)};
    if (!res_kind) {
      return std::unexpected{res_kind.error()};
    }
    if (*res_kind == core::XmlKind::eEnd) {
      return fn_fail(core::ErrorCode::kParse, "xlsx: no root element");
    }
    if (*res_kind == core::XmlKind::eElem) {
      return {};
    }
  }
}

}
