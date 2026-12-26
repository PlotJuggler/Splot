// SPDX-License-Identifier: Apache-2.0
#include "splot/axis/scale_div.h"

#include <algorithm>
#include <utility>

namespace splot {

void ScaleDiv::invert() {
  std::swap(lower, upper);
  for (std::vector<double>* ticks : { &minor, &medium, &major }) {
    std::reverse(ticks->begin(), ticks->end());
  }
}

}  // namespace splot
