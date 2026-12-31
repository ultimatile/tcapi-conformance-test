#pragma once

#include <tcapi/tcapi.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numeric>
#include <type_traits>
#include <vector>

namespace tcapict {

/// True when `actual` differs from `expected` by less than `tol`, or equals it
/// when `tol` is zero. A NaN is close to nothing.
inline bool close_within(double actual, double expected, double tol) {
  return tol == 0 ? actual == expected : std::abs(actual - expected) < tol;
}

/// True when `actual` and `expected` hold equally many values and some order of
/// `actual` agrees with `expected` value by value, each real and each imaginary
/// part by close_within. It tries every order, so it suits the few values of a
/// test's spectrum. Sorting both lists first would not do for complex values:
/// rounding can order two equal real parts either way.
inline bool
close_in_some_order(const std::vector<std::complex<double>> &actual,
                    const std::vector<std::complex<double>> &expected,
                    double tol) {
  if (actual.size() != expected.size()) {
    return false;
  }
  std::vector<std::size_t> order(actual.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  do {
    bool all_close = true;
    for (std::size_t i = 0; all_close && i < order.size(); ++i) {
      const auto &value = actual[order[i]];
      all_close = close_within(value.real(), expected[i].real(), tol) &&
                  close_within(value.imag(), expected[i].imag(), tol);
    }
    if (all_close) {
      return true;
    }
  } while (std::next_permutation(order.begin(), order.end()));
  return false;
}

/// Construct an element value from real and imaginary parts.
/// For real tensor types, the imaginary part is ignored.
/// Backends with non-standard element types (e.g. cuDoubleComplex) should
/// specialize this.
template <typename TenT>
tcapi::elem_t<TenT> make_elem(double real, double imag = 0.0) {
  using elem_type = tcapi::elem_t<TenT>;
  using cplx_type = tcapi::cplx_t<TenT>;
  if constexpr (std::is_same_v<elem_type, cplx_type>) {
    return elem_type(real, imag);
  } else {
    // NOLINTNEXTLINE(bugprone-narrowing-conversions) -- elem_t is always floating-point in TCAPI
    return static_cast<elem_type>(real);
  }
}

/// Builds a coordinate from loop indices, converting each to the backend's
/// `elem_coor_t`. A braced list of `std::size_t` indices is a narrowing
/// conversion, which list-initialization rejects, whenever `elem_coor_t`
/// cannot represent every `std::size_t` value.
template <typename TenT, typename... Ix>
tcapi::elem_coors_t<TenT> coors_of(Ix... ix) {
  return {static_cast<tcapi::elem_coor_t<TenT>>(ix)...};
}

/// Reads `coors` as a {row, col} coordinate of a `rows` x `cols` tensor.
/// Returns false, leaving `row` and `col` unspecified, when it is not one.
/// "Callbacks the backend invokes" in CONTRIBUTING.md says which callbacks
/// call this.
template <typename Coors>
bool coors_2d(const Coors &coors, std::ptrdiff_t rows, std::ptrdiff_t cols,
              std::ptrdiff_t &row, std::ptrdiff_t &col) {
  if (coors.size() != 2) {
    return false;
  }
  row = static_cast<std::ptrdiff_t>(coors[0]);
  col = static_cast<std::ptrdiff_t>(coors[1]);
  return row >= 0 && row < rows && col >= 0 && col < cols;
}

/// Extract the real part of an element as double.
/// Backends with non-standard element types should specialize.
template <typename TenT> double real_part(tcapi::elem_t<TenT> elem) {
  using elem_type = tcapi::elem_t<TenT>;
  using cplx_type = tcapi::cplx_t<TenT>;
  if constexpr (std::is_same_v<elem_type, cplx_type>) {
    return std::real(elem);
  } else {
    return static_cast<double>(elem);
  }
}

/// Extract the imaginary part of an element as double.
/// Returns 0.0 for real tensor types.
template <typename TenT> double imag_part(tcapi::elem_t<TenT> elem) {
  using elem_type = tcapi::elem_t<TenT>;
  using cplx_type = tcapi::cplx_t<TenT>;
  if constexpr (std::is_same_v<elem_type, cplx_type>) {
    return std::imag(elem);
  } else {
    return 0.0;
  }
}

/// True when the tensor type's element type is complex.
/// Tests branch on this to guard assertions that only make sense for complex
/// elements (e.g. verifying a non-zero imaginary part).
template <typename TenT>
inline constexpr bool is_complex_v =
    std::is_same_v<tcapi::elem_t<TenT>, tcapi::cplx_t<TenT>>;

/// True when the tensor type's real_t is single-precision (float).
/// Tests can branch on this when accumulation-heavy operations need a
/// coarser tolerance than the fixture's default epsilon.
template <typename TenT>
inline constexpr bool is_single_precision_v =
    std::is_same_v<tcapi::real_t<TenT>, float>;

} // namespace tcapict
