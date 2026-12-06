module cppxls.core;

import std;

namespace cppxls::core {

namespace {

[[nodiscard]] auto fn_ns_bound(const XmlCursor& cur,
                               std::string_view str_prefix) -> bool {
  for (auto it_ns{cur.vec_ns.rbegin()}; it_ns != cur.vec_ns.rend(); ++it_ns) {
    if (it_ns->first == str_prefix) {
      return true;
    }
  }
  return false;
}

}

[[nodiscard]] auto fn_local_of(const XmlCursor& cur, std::string_view str_raw,
                               bool b_attr) -> std::string_view {
  const std::size_t kst_colon{str_raw.find(':')};
  if (kst_colon == std::string_view::npos || kst_colon == 0) {
    return str_raw;
  }
  const std::string_view str_prefix{str_raw.substr(0, kst_colon)};
  const std::string_view str_local{str_raw.substr(kst_colon + 1)};
  if (str_local.empty() || str_local.find(':') != std::string_view::npos) {
    return str_raw;
  }
  if (str_prefix == "xml" || (b_attr && str_prefix == "xmlns") ||
      fn_ns_bound(cur, str_prefix)) {
    return str_local;
  }
  return str_raw;
}

auto xml_local_name(const XmlCursor& cur) -> std::string_view {
  return cur.str_name;
}

auto xml_value(const XmlCursor& cur) -> std::string_view {
  return cur.str_value;
}

auto xml_attr(const XmlCursor& cur, std::string_view str_name)
    -> std::optional<std::string> {
  for (const auto& pair_a : cur.vec_attrs) {
    if (fn_local_of(cur, pair_a.first, true) == str_name) {
      return std::optional<std::string>{pair_a.second};
    }
  }
  return std::nullopt;
}

auto xml_attr_view(const XmlCursor& cur, std::string_view str_name)
    -> std::optional<std::string_view> {
  for (const auto& pair_a : cur.vec_attrs) {
    if (fn_local_of(cur, pair_a.first, true) == str_name) {
      return std::optional<std::string_view>{pair_a.second};
    }
  }
  return std::nullopt;
}

auto xml_depth(const XmlCursor& cur) -> int {
  return cur.i_depth_event;
}

auto xml_empty(const XmlCursor& cur) -> bool {
  return cur.b_elem_empty;
}

auto xml_had_error(const XmlCursor& cur) -> bool {
  return cur.b_bad;
}

auto xml_attr_pick3(const XmlCursor& cur, std::string_view str_a,
                    std::string_view str_b, std::string_view str_c)
    -> XmlPick3 {
  XmlPick3 pick;
  for (const auto& pair_a : cur.vec_attrs) {
    const std::string_view str_attr{fn_local_of(cur, pair_a.first, true)};
    if (!pick.opt_a.has_value() && str_attr == str_a) {
      pick.opt_a = std::optional<std::string_view>{pair_a.second};
    } else if (!pick.opt_b.has_value() && str_attr == str_b) {
      pick.opt_b = std::optional<std::string_view>{pair_a.second};
    } else if (!pick.opt_c.has_value() && str_attr == str_c) {
      pick.opt_c = std::optional<std::string_view>{pair_a.second};
    }
    if (pick.opt_a.has_value() && pick.opt_b.has_value() &&
        pick.opt_c.has_value()) {
      break;
    }
  }
  return pick;
}

}
