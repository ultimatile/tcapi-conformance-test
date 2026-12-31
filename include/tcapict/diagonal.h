#pragma once

// Check of TCAPI V1's diagonal tensor: a second-order tensor of shape {n, n}
// whose off-diagonal elements are zero. See "Diagonal tensors" in
// CONTRIBUTING.md.

#include <tcapict/assertion.h>
#include <tcapict/elem_helper.h>
#include <tcapict/skip.h>

#include <cmath>
#include <complex>
#include <cstddef>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace tcapict {

/// How expect_diagonal_at compares the diagonal with the expected values, each
/// comparison within its tolerance.
enum class diag_order {
  /// The element at {i, i} is compared with expected[i].
  as_listed,
  /// The diagonal is compared with the expected values as a multiset, by
  /// close_in_some_order. For outputs whose order TCAPI V1 leaves open, such as
  /// eig's.
  any,
};

// Guarded by TCAPICT_HAS_DIAGONAL_CHECK (include/tcapict/skip.h), the APIs it
// calls, which every test calling it also requires.
#if defined(TCAPICT_HAS_DIAGONAL_CHECK)

/// Asserts that `tensor`, of any tensor type, is a diagonal tensor holding
/// `expected` on its diagonal, with n = expected.size(). It takes any tensor
/// type because the `sigma` of svd and of trunc_svd and the `lambda_mat` of
/// eigh are real_ten_t<TenT>, and the `lambda_mat` of eig is cplx_ten_t<TenT>;
/// `ctx` is the context the operation that produced `tensor` was called with.
/// It checks order 2, shape {n, n} and size n * n, in that order before any
/// element is read, then every element. An off-diagonal element must be exactly
/// zero in both parts. The real and the imaginary part of a diagonal element
/// must each differ from the expected value's by less than `tol`, or equal it
/// when `tol` is zero; the imaginary part of a real element is zero.
/// `arrangement` says which diagonal element each expected value is compared
/// with. A mismatch, or a std::exception from order, shape, size or get_elem,
/// is reported at `file`:`line`. Call it through TCAPICT_EXPECT_DIAGONAL, which
/// passes the caller's location.
template <typename Ctx, typename DiagT>
void expect_diagonal_at(const char *file, int line, Ctx &ctx,
                        const DiagT &tensor,
                        const std::vector<std::complex<double>> &expected,
                        double tol,
                        diag_order arrangement = diag_order::as_listed) {
  const std::size_t n = expected.size();
  if (n == 0) {
    detail::fail_at(file, line, "expect_diagonal_at: no expected values given");
  }
  for (std::size_t i = 0; i < n; ++i) {
    if (std::isnan(expected[i].real()) || std::isnan(expected[i].imag())) {
      detail::fail_at(file, line,
                      "expect_diagonal_at: expected value " +
                          std::to_string(i) + " is NaN");
    }
  }
  auto text = [](double v) {
    std::ostringstream oss;
    oss << std::setprecision(std::numeric_limits<double>::max_digits10) << v;
    return oss.str();
  };
  auto coors_text = [](std::size_t i, std::size_t j) {
    return "{" + std::to_string(i) + ", " + std::to_string(j) + "}";
  };

  const auto actual_order = detail::nothrow_call(
      file, line, [&] { return tcapi::order(ctx, tensor); });
  if (actual_order != 2) {
    std::ostringstream oss;
    oss << "order " << actual_order << " != expected 2";
    detail::fail_at(file, line, oss.str());
  }
  const auto shape = detail::nothrow_call(
      file, line, [&] { return tcapi::shape(ctx, tensor); });
  if (shape.size() != 2 || static_cast<std::size_t>(shape[0]) != n ||
      static_cast<std::size_t>(shape[1]) != n) {
    std::ostringstream oss;
    oss << "shape {";
    for (std::size_t b = 0; b < shape.size(); ++b) {
      oss << (b == 0 ? "" : ", ") << shape[b];
    }
    oss << "} != expected {" << n << ", " << n << "}";
    detail::fail_at(file, line, oss.str());
  }
  const auto size = detail::nothrow_call(
      file, line, [&] { return tcapi::size(ctx, tensor); });
  if (static_cast<std::size_t>(size) != n * n) {
    std::ostringstream oss;
    oss << "size " << size << " != expected " << n * n;
    detail::fail_at(file, line, oss.str());
  }

  auto list_text = [&text](const std::vector<std::complex<double>> &values) {
    std::string list;
    for (const auto &v : values) {
      list += (list.empty() ? "(" : ", (") + text(v.real()) + ", " +
              text(v.imag()) + ")";
    }
    return "{" + list + "}";
  };
  auto fail_part = [&](const char *part, std::size_t i, std::size_t j,
                       double actual, double wanted) {
    detail::fail_at(file, line,
                    std::string(part) + " part at " + coors_text(i, j) +
                        " differs: " + text(actual) + " != " + text(wanted) +
                        " (|difference| " + text(std::abs(actual - wanted)) +
                        ", tolerance " + text(tol) + ")");
  };

  std::vector<std::complex<double>> diagonal(n);
  for (std::size_t i = 0; i < n; ++i) {
    for (std::size_t j = 0; j < n; ++j) {
      const auto elem = detail::nothrow_call(file, line, [&] {
        return tcapi::get_elem(ctx, tensor, coors_of<DiagT>(i, j));
      });
      const double re = real_part<DiagT>(elem);
      const double im = imag_part<DiagT>(elem);
      if (i != j) {
        // TCAPI V1 defines a diagonal tensor as one "whose off-diagonal logical
        // tensor elements are zero", so no tolerance applies.
        if (re != 0.0 || im != 0.0) {
          std::string value = text(re);
          if constexpr (is_complex_v<DiagT>) {
            value = "(" + value + ", " + text(im) + ")";
          }
          detail::fail_at(file, line,
                          "off-diagonal element at " + coors_text(i, j) +
                              " is " + value + ", not exactly zero");
        }
        continue;
      }
      if (arrangement == diag_order::as_listed) {
        if (!close_within(im, expected[i].imag(), tol)) {
          fail_part("imaginary", i, i, im, expected[i].imag());
        }
        if (!close_within(re, expected[i].real(), tol)) {
          fail_part("real", i, i, re, expected[i].real());
        }
      }
      diagonal[i] = {re, im};
    }
  }

  if (arrangement == diag_order::any &&
      !close_in_some_order(diagonal, expected, tol)) {
    detail::fail_at(file, line,
                    "diagonal " + list_text(diagonal) +
                        " agrees with expected " + list_text(expected) +
                        " in no order (tolerance " + text(tol) + ")");
  }
}

/// expect_diagonal_at with real expected values.
template <typename Ctx, typename DiagT>
void expect_diagonal_at(const char *file, int line, Ctx &ctx,
                        const DiagT &tensor,
                        const std::vector<double> &expected, double tol,
                        diag_order arrangement = diag_order::as_listed) {
  expect_diagonal_at(
      file, line, ctx, tensor,
      std::vector<std::complex<double>>(expected.begin(), expected.end()), tol,
      arrangement);
}

/// The real parts of the diagonal of `tensor`, of any tensor type, read at
/// {i, i}, after asserting that it is square and second-order; for comparing
/// two diagonal tensors with each other through expect_diagonal_at. A
/// std::exception from shape or get_elem is reported at `file`:`line`. Call it
/// through TCAPICT_REAL_DIAGONAL_OF, which passes the caller's location.
template <typename Ctx, typename DiagT>
std::vector<double> real_diagonal_of_at(const char *file, int line, Ctx &ctx,
                                        const DiagT &tensor) {
  const auto shape = detail::nothrow_call(
      file, line, [&] { return tcapi::shape(ctx, tensor); });
  if (shape.size() != 2 || shape[0] != shape[1]) {
    detail::fail_at(file, line,
                    "real_diagonal_of_at: not a square second-order tensor");
  }
  const auto n = static_cast<std::size_t>(shape[0]);
  if (n == 0) {
    detail::fail_at(file, line,
                    "real_diagonal_of_at: the tensor has shape {0, 0}");
  }
  std::vector<double> diagonal(n);
  for (std::size_t i = 0; i < n; ++i) {
    diagonal[i] = real_part<DiagT>(detail::nothrow_call(file, line, [&] {
      return tcapi::get_elem(ctx, tensor, coors_of<DiagT>(i, i));
    }));
  }
  return diagonal;
}

/// expect_diagonal_at with real expected values in an array, as the diag tests
/// hold them; a braced list such as {3.0, 1.0} also binds here.
template <typename Ctx, typename DiagT, std::size_t N>
void expect_diagonal_at(const char *file, int line, Ctx &ctx,
                        const DiagT &tensor, const double (&expected)[N],
                        double tol,
                        diag_order arrangement = diag_order::as_listed) {
  expect_diagonal_at(file, line, ctx, tensor,
                     std::vector<double>(expected, expected + N), tol,
                     arrangement);
}

#endif

} // namespace tcapict

/// expect_diagonal_at with the caller's file and line:
/// TCAPICT_EXPECT_DIAGONAL(ctx, tensor, expected, tol[, arrangement]).
/// Variadic so a braced list of expected values passes through the
/// preprocessor.
#define TCAPICT_EXPECT_DIAGONAL(...)                                           \
  ::tcapict::expect_diagonal_at(__FILE__, __LINE__, __VA_ARGS__)

/// real_diagonal_of_at with the caller's file and line:
/// TCAPICT_REAL_DIAGONAL_OF(ctx, tensor).
#define TCAPICT_REAL_DIAGONAL_OF(...)                                          \
  ::tcapict::real_diagonal_of_at(__FILE__, __LINE__, __VA_ARGS__)
