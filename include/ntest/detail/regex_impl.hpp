//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest's regular expressions (test.hpp says which): a pattern is checked
// once (regex_error), then interpreted in place by backtracking, with the
// groups being matched as a chain of frames on the stack: no allocation,
// and a budget of steps and of nested calls that fails safe.
#ifndef NTEST_DETAIL_REGEX_IMPL_HPP
#define NTEST_DETAIL_REGEX_IMPL_HPP

#include <ntest/test.hpp>

namespace ntest {
inline namespace NTEST_ABI {
namespace regex {

constexpr long max_steps = 100000;
constexpr int max_depth = 256;
constexpr int max_groups = 16;

NTEST_IMPL char quantifier(char c) {
  return c == '*' || c == '+' || c == '?' ? c : '\0';
}

NTEST_IMPL bool is_class(char c) {
  return c == 'd' || c == 'w' || c == 's' || c == 'D' || c == 'W' || c == 'S';
}

NTEST_IMPL bool is_alnum(unsigned char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
         (c >= 'A' && c <= 'Z');
}

// c of the class of \d \w \s, or of \D \W \S.
NTEST_IMPL bool of_class(char escape, unsigned char c) {
  bool in;
  switch (escape | 0x20) {
  case 'd':
    in = c >= '0' && c <= '9';
    break;
  case 'w':
    in = is_alnum(c) || c == '_';
    break;
  default:
    in = c == ' ' || (c >= '\t' && c <= '\r');
  }
  return in == (escape >= 'a');
}

// Past the atom at p: an escape, a [class], or a character.
NTEST_IMPL const char *atom_end(const char *p) {
  if (*p == '\\') {
    return p[1] != '\0' ? p + 2 : p + 1;
  }
  if (*p != '[') {
    return p + 1;
  }
  ++p;
  if (*p == '^') {
    ++p;
  }
  if (*p == ']') {
    ++p;
  }
  while (*p != '\0' && *p != ']') {
    p += *p == '\\' && p[1] != '\0' ? 2 : 1;
  }
  return *p != '\0' ? p + 1 : p;
}

// Whether c is of the atom at p: . an escape, a [class] or a character.
NTEST_IMPL bool one(const char *p, unsigned char c) {
  if (*p == '.') {
    return true;
  }
  if (*p == '\\') {
    return is_class(p[1]) ? of_class(p[1], c)
                          : static_cast<unsigned char>(p[1]) == c;
  }
  if (*p != '[') {
    return static_cast<unsigned char>(*p) == c;
  }
  ++p;
  const bool negated = *p == '^';
  if (negated) {
    ++p;
  }
  bool found = false;
  for (bool first = true; first || *p != ']'; first = false) {
    unsigned char low;
    if (*p == '\\') {
      if (is_class(p[1])) {
        found = found || of_class(p[1], c);
        p += 2;
        continue;
      }
      low = static_cast<unsigned char>(p[1]);
      p += 2;
    } else {
      low = static_cast<unsigned char>(*p++);
    }
    unsigned char high = low;
    if (*p == '-' && p[1] != ']') {
      const bool escape = p[1] == '\\';
      high = static_cast<unsigned char>(p[escape ? 2 : 1]);
      p += escape ? 3 : 2;
    }
    found = found || (low <= c && c <= high);
  }
  return found != negated;
}

// The ')' of the group whose '(' is at p.
NTEST_IMPL const char *group_close(const char *p) {
  int depth = 0;
  for (;;) {
    if (*p == '(') {
      ++depth;
    } else if (*p == ')' && --depth == 0) {
      return p;
    }
    p = atom_end(p);
  }
}

// The end of the alternative at p: its '|', or the ')' or end of its group.
NTEST_IMPL const char *alternative_end(const char *p) {
  int depth = 0;
  for (;; p = atom_end(p)) {
    if (*p == '\0' || (depth == 0 && (*p == '|' || *p == ')'))) {
      return p;
    }
    depth += *p == '(' ? 1 : *p == ')' ? -1 : 0;
  }
}

// A search of one pattern, valid, in one text.
struct Matcher {
  // A group being matched: where it is in the pattern, its quantifier,
  // where in the text this repetition began, and the group around it.
  struct Group {
    const char *open, *close;
    char quantifier;
    const char *start;
    const Group *up;
  };
  const char *text;
  long steps;
  int depth;
  bool exhausted;

  // p: after a '(' or at the pattern's start; any alternative, then the rest
  bool alternatives(const char *p, const char *s, const Group *k) {
    for (;;) {
      if (sequence(p, s, k)) {
        return true;
      }
      p = alternative_end(p);
      if (exhausted || *p != '|') {
        return false;
      }
      ++p;
    }
  }

  bool sequence(const char *p, const char *s, const Group *k) {
    if (exhausted || --steps < 0 || depth == max_depth) {
      exhausted = true;
      return false;
    }
    ++depth;
    const bool found = rest(p, s, k);
    --depth;
    return found;
  }

  bool rest(const char *p, const char *s, const Group *k) {
    for (;;) {
      switch (*p) {
      case '\0':
        return true;
      case '|':
        // this alternative matched: past the others
        do {
          p = alternative_end(p + 1);
        } while (*p == '|');
        continue;
      case ')':
        return closed(k, s);
      case '^':
        if (s != text) {
          return false;
        }
        ++p;
        continue;
      case '$':
        if (*s != '\0') {
          return false;
        }
        ++p;
        continue;
      case '(': {
        const char *close = group_close(p);
        const char q = quantifier(close[1]);
        const Group group{p, close, q, s, k};
        if (alternatives(p + 1, s, &group)) {
          return true;
        }
        if (exhausted || (q != '*' && q != '?')) {
          return false;
        }
        p = close + 2;
        continue;
      }
      default: {
        const char *end = atom_end(p);
        const char q = quantifier(*end);
        if (q == '\0') {
          if (*s == '\0' || !one(p, static_cast<unsigned char>(*s))) {
            return false;
          }
          ++s;
          p = end;
          continue;
        }
        long n = 0;
        while (s[n] != '\0' && (q != '?' || n == 0) &&
               one(p, static_cast<unsigned char>(s[n]))) {
          ++n;
        }
        steps -= n;
        for (long i = n; i >= (q == '+' ? 1 : 0); --i) {
          if (sequence(end + 1, s + i, k)) {
            return true;
          }
          if (exhausted) {
            return false;
          }
        }
        return false;
      }
      }
    }
  }

  // The group k matched up to s: again (*, +) where that moved on, else
  // what follows it.
  bool closed(const Group *k, const char *s) {
    if ((k->quantifier == '*' || k->quantifier == '+') && s != k->start) {
      const Group again{k->open, k->close, k->quantifier, s, k->up};
      if (alternatives(k->open + 1, s, &again)) {
        return true;
      }
      if (exhausted) {
        return false;
      }
    }
    return sequence(k->close + (k->quantifier != '\0' ? 2 : 1), s, k->up);
  }
};

// Why the class at p is not taken; where.
NTEST_IMPL const char *class_error(const char *p, const char *&at) {
  const char *open = p++;
  if (*p == '^') {
    ++p;
  }
  for (bool first = true; first || *p != ']'; first = false) {
    at = p;
    if (*p == '\0') {
      at = open;
      return "missing ]";
    }
    bool from_class = false;
    if (*p == '\\') {
      if (p[1] == '\0') {
        at = open;
        return "missing ]";
      }
      if (is_alnum(static_cast<unsigned char>(p[1])) && !is_class(p[1])) {
        return "an escape ntest does not take (\\d \\w \\s \\D \\W \\S are)";
      }
      from_class = is_class(p[1]);
      p += 2;
    } else {
      ++p;
    }
    if (*p == '-' && p[1] != ']' && p[1] != '\0') {
      const unsigned char low = static_cast<unsigned char>(p[-1]);
      const bool escape = p[1] == '\\';
      const char high = p[escape ? 2 : 1];
      if (from_class ||
          (escape &&
           (high == '\0' || is_alnum(static_cast<unsigned char>(high))))) {
        return "a range from or to a class or letter escape";
      }
      if (static_cast<unsigned char>(high) < low) {
        return "a range out of order";
      }
      p += escape ? 3 : 2;
    }
  }
  return nullptr;
}

} // namespace regex

NTEST_OUTLINE const char *regex_error(const char *pattern, size_t *at) {
  using namespace regex;
  const char *open[max_groups];
  int depth = 0;
  bool atom = false; // what precedes may be repeated
  const char *p = pattern, *where = pattern, *why = nullptr;
  while (why == nullptr && *p != '\0') {
    where = p;
    switch (*p) {
    case '*':
    case '+':
    case '?':
      if (!atom) {
        why = p > pattern && quantifier(p[-1]) != '\0'
                  ? "a quantifier of a quantifier (lazy, possessive) is not "
                    "taken"
                  : "nothing to repeat";
      }
      atom = false;
      ++p;
      break;
    case '{':
      why = "{n,m} is not taken (\\{ is the character)";
      break;
    case '(':
      if (p[1] == '?') {
        why = "(?...) is not taken";
      } else if (depth == max_groups) {
        why = "groups nested more than 16 deep";
      } else {
        open[depth++] = p++;
        atom = false;
      }
      break;
    case ')':
      if (depth == 0) {
        why = "unmatched )";
      } else {
        --depth;
        ++p;
        atom = true;
      }
      break;
    case '|':
    case '^':
    case '$':
      ++p;
      atom = false;
      break;
    case '\\':
      if (p[1] == '\0') {
        why = "a \\ at the end";
      } else if (is_alnum(static_cast<unsigned char>(p[1])) &&
                 !is_class(p[1])) {
        why = "an escape ntest does not take (\\d \\w \\s \\D \\W \\S are)";
      } else {
        p += 2;
        atom = true;
      }
      break;
    case '[':
      why = class_error(p, where);
      p = atom_end(p);
      atom = true;
      break;
    default:
      ++p;
      atom = true;
    }
  }
  if (why == nullptr && depth > 0) {
    where = open[depth - 1];
    why = "missing )";
  }
  if (why != nullptr && at != nullptr) {
    *at = static_cast<size_t>(where - pattern);
  }
  return why;
}

NTEST_OUTLINE int regex_search(const char *pattern, const char *text) {
  if (regex_error(pattern) != nullptr) {
    return -1;
  }
  regex::Matcher m{text, regex::max_steps, 0, false};
  for (const char *s = text;; ++s) {
    if (m.alternatives(pattern, s, nullptr)) {
      return 1;
    }
    if (m.exhausted) {
      return -1;
    }
    if (*s == '\0') {
      return 0;
    }
  }
}

} // namespace NTEST_ABI
} // namespace ntest

#endif
