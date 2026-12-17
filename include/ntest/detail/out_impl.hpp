//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest's printing: Out, and the values of checks, numbers and doubles
// among them, without the C library.
#ifndef NTEST_DETAIL_OUT_IMPL_HPP
#define NTEST_DETAIL_OUT_IMPL_HPP

#include <ntest/test.hpp>

namespace ntest {
inline namespace NTEST_ABI {
namespace detail {

NTEST_IMPL size_t length(const char *text) {
  size_t n = 0;
  while (text[n] != '\0') {
    ++n;
  }
  return n;
}

// A number of up to 1280 bits, of 32-bit words from the least significant:
// the exact arithmetic of a double's shortest digits.
struct Big {
  uint32_t word[40];
  int size;
};

NTEST_IMPL void set(Big &b, uint64_t x, int shift) {
  b.size = 0;
  for (int i = 0; i < shift / 32; ++i) {
    b.word[b.size++] = 0;
  }
  shift %= 32;
  const uint64_t low = x << shift;
  const uint64_t high = shift == 0 ? 0 : x >> (64 - shift);
  b.word[b.size++] = static_cast<uint32_t>(low);
  b.word[b.size++] = static_cast<uint32_t>(low >> 32);
  b.word[b.size++] = static_cast<uint32_t>(high);
  while (b.size > 0 && b.word[b.size - 1] == 0) {
    --b.size;
  }
}

NTEST_IMPL void multiply(Big &b, uint32_t m) {
  uint64_t carry = 0;
  for (int i = 0; i < b.size; ++i) {
    carry += static_cast<uint64_t>(b.word[i]) * m;
    b.word[i] = static_cast<uint32_t>(carry);
    carry >>= 32;
  }
  if (carry != 0) {
    b.word[b.size++] = static_cast<uint32_t>(carry);
  }
}

// a + b compared with c: -1, 0 or 1.
NTEST_IMPL int compare(const Big &a, const Big &b, const Big &c) {
  uint32_t sum[41];
  uint64_t carry = 0;
  int n = a.size > b.size ? a.size : b.size;
  for (int i = 0; i < n; ++i) {
    carry += static_cast<uint64_t>(i < a.size ? a.word[i] : 0) +
             (i < b.size ? b.word[i] : 0);
    sum[i] = static_cast<uint32_t>(carry);
    carry >>= 32;
  }
  if (carry != 0) {
    sum[n++] = static_cast<uint32_t>(carry);
  }
  while (n > 0 && sum[n - 1] == 0) {
    --n;
  }
  if (n != c.size) {
    return n < c.size ? -1 : 1;
  }
  for (int i = n - 1; i >= 0; --i) {
    if (sum[i] != c.word[i]) {
      return sum[i] < c.word[i] ? -1 : 1;
    }
  }
  return 0;
}

// a -= b, b <= a.
NTEST_IMPL void subtract(Big &a, const Big &b) {
  int64_t borrow = 0;
  for (int i = 0; i < a.size; ++i) {
    borrow += static_cast<int64_t>(a.word[i]) - (i < b.size ? b.word[i] : 0);
    a.word[i] = static_cast<uint32_t>(borrow);
    borrow = borrow < 0 ? -1 : 0;
  }
  while (a.size > 0 && a.word[a.size - 1] == 0) {
    --a.size;
  }
}

// The shortest digits that read back as f * 2^e, a float's or a double's
// (bits of its significand, hidden bit included; e of its subnormals), as
// Steele and White's free-format algorithm finds them: the value is
// 0.DIGITS * 10^point. The number of digits.
NTEST_IMPL int shortest(uint64_t f, int e, int bits, int least, char *digits,
                        int &point) {
  Big r, s, high, low, zero;
  zero.size = 0;
  // r / s the value, high and low half the gaps to its neighbours (the
  // one below nearer at a power of two)
  const bool closer = f == uint64_t{1} << (bits - 1) && e > least;
  const int up = closer ? 2 : 1;
  if (e >= 0) {
    set(r, f, e + up);
    set(s, 2u * static_cast<unsigned>(up), 0);
    set(high, 1, e + up - 1);
    set(low, 1, e);
  } else {
    set(r, f, up);
    set(s, 1, 1 - e + up - 1);
    set(high, static_cast<unsigned>(up), 0);
    set(low, 1, 0);
  }
  // 10^point just above the value: an estimate, of log10(2) as
  // 78913 / 2^18, then corrected
  int top = e;
  for (uint64_t x = f; x > 1; x >>= 1) {
    ++top;
  }
  point = (top * 78913 >> 18) + 1;
  for (int k = point; k > 0; --k) {
    multiply(s, 10);
  }
  for (int k = point; k < 0; ++k) {
    multiply(r, 10);
    multiply(high, 10);
    multiply(low, 10);
  }
  // with an even significand a reader rounds the bounds to it: they are in
  const int out = (f & 1) == 0 ? 0 : 1;
  while (compare(r, high, s) >= out) {
    multiply(s, 10);
    ++point;
  }
  for (;;) {
    Big r10 = r, high10 = high;
    multiply(r10, 10);
    multiply(high10, 10);
    if (compare(r10, high10, s) >= out) {
      break;
    }
    r = r10;
    high = high10;
    multiply(low, 10);
    --point;
  }
  int n = 0;
  for (;;) {
    multiply(r, 10);
    multiply(high, 10);
    multiply(low, 10);
    int digit = 0;
    while (compare(r, zero, s) >= 0) {
      subtract(r, s);
      ++digit;
    }
    const bool below = compare(r, zero, low) < 1 - out;
    const bool above = compare(r, high, s) >= out;
    if (below || above) {
      if (above && (!below || compare(r, r, s) >= 0)) {
        ++digit;
      }
      digits[n++] = static_cast<char>('0' + digit);
      return n;
    }
    digits[n++] = static_cast<char>('0' + digit);
  }
}

NTEST_IMPL void unsigned_number(Out &out, uint64_t x) {
  char text[20];
  int n = 0;
  do {
    text[n++] = static_cast<char>('0' + x % 10);
    x /= 10;
  } while (x != 0);
  while (n > 0) {
    out << text[--n];
  }
}

NTEST_IMPL uint64_t bits_of(double x) {
#if defined(_MSC_VER)
  union {
    double d;
    uint64_t u;
  } v;
  v.d = x;
  return v.u;
#else
  return __builtin_bit_cast(uint64_t, x);
#endif
}

NTEST_IMPL uint32_t bits_of(float x) {
#if defined(_MSC_VER)
  union {
    float f;
    uint32_t u;
  } v;
  v.f = x;
  return v.u;
#else
  return __builtin_bit_cast(uint32_t, x);
#endif
}

NTEST_IMPL void real(Out &out, double x, bool single) {
  const uint64_t bits = bits_of(x);
  if (bits >> 63 != 0) {
    out << '-';
  }
  const int exponent = static_cast<int>(bits >> 52 & 0x7ff);
  const uint64_t fraction = bits & ((uint64_t{1} << 52) - 1);
  if (exponent == 0x7ff) {
    out << (fraction != 0 ? "nan" : "inf");
    return;
  }
  char digits[20];
  int n = 1, point = 1;
  if (exponent == 0 && fraction == 0) {
    digits[0] = '0';
  } else if (single) {
    // a float, which a double holds exactly
    const uint32_t f = bits_of(static_cast<float>(x)) & 0x7fffffffu;
    const int e = static_cast<int>(f >> 23);
    const uint32_t m = f & 0x7fffffu;
    n = e == 0 ? shortest(m, -149, 24, -149, digits, point)
               : shortest(m | 0x800000u, e - 150, 24, -149, digits, point);
  } else {
    n = exponent == 0 ? shortest(fraction, -1074, 53, -1074, digits, point)
                      : shortest(fraction | uint64_t{1} << 52, exponent - 1075,
                                 53, -1074, digits, point);
  }
  if (point > 0 && point <= 17) {
    for (int i = 0; i < point || i < n; ++i) {
      if (i == point) {
        out << '.';
      }
      out << (i < n ? digits[i] : '0');
    }
  } else if (point <= 0 && point > -5) {
    out << "0.";
    for (int i = point; i < 0; ++i) {
      out << '0';
    }
    out.write(digits, static_cast<size_t>(n));
  } else {
    out << digits[0];
    if (n > 1) {
      out << '.';
      out.write(digits + 1, static_cast<size_t>(n - 1));
    }
    out << (point - 1 < 0 ? "e-" : "e+");
    unsigned_number(
        out, static_cast<uint64_t>(point - 1 < 0 ? 1 - point : point - 1));
  }
  if (single) {
    out << 'f';
  }
}

// c in quotes q, escaped as C escapes it.
NTEST_IMPL void escaped(Out &out, char c, char q) {
  const auto u = static_cast<unsigned char>(c);
  if (c == q || c == '\\') {
    out << '\\' << c;
  } else if (c == '\n') {
    out << "\\n";
  } else if (c == '\t') {
    out << "\\t";
  } else if (c == '\r') {
    out << "\\r";
  } else if (u < 0x20 || u == 0x7f) {
    out << "\\x" << "0123456789abcdef"[u >> 4] << "0123456789abcdef"[u & 15];
  } else {
    out << c;
  }
}

} // namespace detail

NTEST_OUTLINE Out &Out::write(const char *data, size_t length) {
  while (length > 0) {
    if (size == capacity) {
      if (to == 0) {
        return *this;
      }
      flush();
    }
    size_t n = capacity - size < length ? capacity - size : length;
    for (size_t i = 0; i < n; ++i) {
      buffer[size + i] = data[i];
    }
    size += n;
    data += n;
    length -= n;
  }
  return *this;
}

NTEST_OUTLINE void Out::flush() {
  if (to != 0) {
    platform::write(to, buffer, size);
    size = 0;
  }
}

NTEST_OUTLINE Out &Out::operator<<(const char *text) {
  return text == nullptr ? write("nullptr", 7)
                         : write(text, detail::length(text));
}

NTEST_OUTLINE Out &Out::operator<<(char c) { return write(&c, 1); }

NTEST_OUTLINE Out &Out::value(const detail::Value &v, bool quoted) {
  using detail::Value;
  switch (v.kind) {
  case Value::unknown:
    return *this << "{?}";
  case Value::boolean:
    return *this << (v.u != 0 ? "true" : "false");
  case Value::character:
    if (!quoted) {
      return *this << static_cast<char>(v.u);
    }
    *this << '\'';
    detail::escaped(*this, static_cast<char>(v.u), '\'');
    return *this << '\'';
  case Value::integer:
    if (v.i < 0) {
      *this << '-';
      detail::unsigned_number(*this, 0 - v.u);
    } else {
      detail::unsigned_number(*this, v.u);
    }
    return *this;
  case Value::natural:
    detail::unsigned_number(*this, v.u);
    return *this;
  case Value::real:
  case Value::single:
    detail::real(*this, v.d, v.kind == Value::single);
    return *this;
  case Value::address: {
    if (v.u == 0) {
      return *this << "nullptr";
    }
    *this << "0x";
    int shift = 60;
    while (shift > 0 && (v.u >> shift & 15) == 0) {
      shift -= 4;
    }
    for (; shift >= 0; shift -= 4) {
      *this << "0123456789abcdef"[v.u >> shift & 15];
    }
    return *this;
  }
  case Value::null:
    return *this << "nullptr";
  case Value::text: {
    if (v.s == nullptr) {
      return *this << "nullptr";
    }
    const size_t n = v.n == ~size_t{0} ? detail::length(v.s) : v.n;
    if (!quoted) {
      return write(v.s, n);
    }
    *this << '"';
    for (size_t i = 0; i < n; ++i) {
      detail::escaped(*this, v.s[i], '"');
    }
    return *this << '"';
  }
  case Value::user:
    v.print(*this, v.object);
    return *this;
  }
  return *this;
}

} // namespace NTEST_ABI
} // namespace ntest

#endif
