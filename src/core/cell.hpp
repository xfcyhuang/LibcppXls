#pragma once

import std;

namespace cppxls::core {

struct MergeRange {
  std::uint16_t u2_r1{0};
  std::uint16_t u2_r2{0};
  std::uint16_t u2_c1{0};
  std::uint16_t u2_c2{0};
};

}
