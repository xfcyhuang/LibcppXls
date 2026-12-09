module cppxls.core;

import std;

namespace cppxls::core {

namespace {

[[nodiscard]] auto fn_ns_bound(const XmlCursor& cur_scan,
                               std::string_view str_prefix) -> bool {
  for (auto it_ns{cur_scan.vec_ns.rbegin()}; it_ns != cur_scan.vec_ns.rend();
       ++it_ns) {
    if (it_ns->first == str_prefix) {
      return true;
    }
  }
  return false;
}

}

[[nodiscard]] auto fn_local_of(const XmlCursor& cur_scan,
                               std::string_view str_raw, bool b_attr)
    -> std::string_view {
  const std::size_t st_colon{str_raw.find(':')};
  if (st_colon == std::string_view::npos || st_colon == 0) {
    return str_raw;
  }
  const std::string_view str_prefix{str_raw.substr(0, st_colon)};
  const std::string_view str_local{str_raw.substr(st_colon + 1)};
  if (str_local.empty() || str_local.find(':') != std::string_view::npos) {
    return str_raw;
  }
  if (str_prefix == "xml" || (b_attr && str_prefix == "xmlns") ||
      fn_ns_bound(cur_scan, str_prefix)) {
    return str_local;
  }
  return str_raw;
}

auto xml_local_name(const XmlCursor& cur_scan) -> std::string_view {
  return cur_scan.str_name;
}

auto xml_value(const XmlCursor& cur_scan) -> std::string_view {
  return cur_scan.str_value;
}

auto xml_attr(const XmlCursor& cur_scan, std::string_view str_name)
    -> std::optional<std::string> {
  for (const auto& pair_a : cur_scan.vec_attrs) {
    if (fn_local_of(cur_scan, pair_a.first, true) == str_name) {
      return std::optional<std::string>{pair_a.second};
    }
  }
  return std::nullopt;
}

auto xml_attr_view(const XmlCursor& cur_scan, std::string_view str_name)
    -> std::optional<std::string_view> {
  for (const auto& pair_a : cur_scan.vec_attrs) {
    if (fn_local_of(cur_scan, pair_a.first, true) == str_name) {
      return std::optional<std::string_view>{pair_a.second};
    }
  }
  return std::nullopt;
}

auto xml_depth(const XmlCursor& cur_scan) -> int {
  return cur_scan.i4_depth_event;
}

auto xml_empty(const XmlCursor& cur_scan) -> bool {
  return cur_scan.b_elem_empty;
}

auto xml_had_error(const XmlCursor& cur_scan) -> bool {
  return cur_scan.b_bad;
}

auto xml_attr_pick3(const XmlCursor& cur_scan, std::string_view str_a,
                    std::string_view str_b, std::string_view str_c)
    -> XmlPick3 {
  XmlPick3 pick_out{};
  for (const auto& pair_a : cur_scan.vec_attrs) {
    const std::string_view str_attr{fn_local_of(cur_scan, pair_a.first, true)};
    if (!pick_out.opt_a.has_value() && str_attr == str_a) {
      pick_out.opt_a = std::optional<std::string_view>{pair_a.second};
    } else if (!pick_out.opt_b.has_value() && str_attr == str_b) {
      pick_out.opt_b = std::optional<std::string_view>{pair_a.second};
    } else if (!pick_out.opt_c.has_value() && str_attr == str_c) {
      pick_out.opt_c = std::optional<std::string_view>{pair_a.second};
    }
    if (pick_out.opt_a.has_value() && pick_out.opt_b.has_value() &&
        pick_out.opt_c.has_value()) {
      break;
    }
  }
  return pick_out;
}

}
