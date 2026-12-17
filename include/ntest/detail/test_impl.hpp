//
// This file is part of ntest project <https://github.com/romanpauk/ntest>
//
// See LICENSE for license and copyright information
// SPDX-License-Identifier: MIT
//

// ntest's runner: the definitions of what test.hpp declares (registration,
// failures, notes, run and its command line), which test.hpp includes
// (header-only) or the library compiles once (NTEST_LINKED, src/ntest.cpp).
#ifndef NTEST_DETAIL_TEST_IMPL_HPP
#define NTEST_DETAIL_TEST_IMPL_HPP

#include <ntest/test.hpp>

#include <ntest/detail/out_impl.hpp>
#include <ntest/detail/platform_impl.hpp>
#include <ntest/detail/regex_impl.hpp>

namespace ntest {
inline namespace NTEST_ABI {
namespace detail {

constexpr int max_patterns = 32;
constexpr size_t max_name = 255;
constexpr size_t max_why = 255;

// The tests, in the order registered (constant-initialized: before any
// static object registers), and how many.
NTEST_IMPL Case *first_case = nullptr;
NTEST_IMPL Case *last_case = nullptr;
NTEST_IMPL unsigned cases = 0;
#if defined(NTEST_LINKED)
NTEST_API size_t checks = 0;
#endif

// The running test: its failures, whether it skipped and why, and its name;
// written by the threads that check, atomically. How failures print (as
// JSON lines, with the repetition), set before any test runs.
struct Running {
  const Case *test;
  size_t failures;
  bool skipped;
  const char *why;
  char why_text[max_why + 1];
  char name[max_name + 1];
  bool json, repeated;
  uint64_t repetition;
};
NTEST_IMPL Running running = {};

template <class T> inline T load(const T &x) {
#if defined(NTEST_FREESTANDING)
  return x;
#elif defined(_MSC_VER)
  return *static_cast<const volatile T *>(&x);
#else
  return __atomic_load_n(&x, __ATOMIC_RELAXED);
#endif
}
template <class T> inline void store(T &x, T value) {
#if defined(NTEST_FREESTANDING)
  x = value;
#elif defined(_MSC_VER)
  *static_cast<volatile T *>(&x) = value;
#else
  __atomic_store_n(&x, value, __ATOMIC_RELAXED);
#endif
}
NTEST_IMPL void count(size_t &x) { increment(x); }

NTEST_IMPL bool equal(const char *a, const char *b) {
  while (*a != '\0' && *a == *b) {
    ++a;
    ++b;
  }
  return *a == *b;
}

// A test's name; of NTEST_T's, NAME<TYPE>, TYPE the type'th of its list,
// split at commas outside <>, (), [] and {}, its spaces trimmed.
NTEST_IMPL void name(const Case &c, Out &out) {
  out << c.name;
  if (c.types == nullptr) {
    return;
  }
  const char *start = c.types;
  int angles = 0, brackets = 0, index = 0;
  for (const char *p = c.types;; ++p) {
    if (*p == '\0' || (*p == ',' && angles == 0 && brackets == 0)) {
      if (index++ == c.type) {
        while (*start == ' ') {
          ++start;
        }
        const char *end = p;
        while (end > start && end[-1] == ' ') {
          --end;
        }
        out << '<';
        out.write(start, static_cast<size_t>(end - start));
        out << '>';
        return;
      }
      if (*p == '\0') {
        return;
      }
      start = p + 1;
    } else if (*p == '(' || *p == '[' || *p == '{') {
      ++brackets;
    } else if (*p == ')' || *p == ']' || *p == '}') {
      --brackets;
    } else if (brackets == 0 && *p == '<') {
      ++angles;
    } else if (brackets == 0 && *p == '>') {
      --angles;
    }
  }
}
NTEST_IMPL const char *name(const Case &c, char (&text)[max_name + 1]) {
  Out out(text, max_name, 0);
  name(c, out);
  text[out.size] = '\0';
  return text;
}

// text, n bytes of it, as a JSON string: in quotes, " and \ escaped, and
// control characters as \u00XX; other bytes as they are.
NTEST_IMPL void json(Out &out, const char *text, size_t n) {
  out << '"';
  for (size_t i = 0; i < n; ++i) {
    const auto u = static_cast<unsigned char>(text[i]);
    if (u == '"' || u == '\\') {
      out << '\\' << text[i];
    } else if (u < 0x20) {
      out << "\\u00" << "0123456789abcdef"[u >> 4]
          << "0123456789abcdef"[u & 15];
    } else {
      out << text[i];
    }
  }
  out << '"';
}
NTEST_IMPL void json(Out &out, const char *text) {
  json(out, text, length(text));
}

// A JSON line's start: {"KIND":NAME (null without one); a place,
// ,"file":FILE,"line":LINE; the running test's repetition, of --repeat
// over 1.
NTEST_IMPL void record(Out &out, const char *kind, const char *name) {
  out << "{\"" << kind << "\":";
  if (name != nullptr) {
    json(out, name);
  } else {
    out << "null";
  }
}
NTEST_IMPL void place(Out &out, const char *file, int line) {
  out << ",\"file\":";
  json(out, file);
  out << ",\"line\":" << line;
}
NTEST_IMPL void repetition(Out &out) {
  if (running.repeated) {
    out << ",\"repetition\":" << running.repetition;
  }
}

// A failure's text: WHAT[: A vs B].
NTEST_IMPL void what_failed(Out &out, const char *what, const Value *a,
                            const Value *b) {
  out << what;
  if (a != nullptr) {
    out << ": ";
    out.value(*a, true);
    out << " vs ";
    out.value(*b, true);
  }
}

// The notes of a thread as JSON objects, outermost first, each text cut to
// room bytes; whether there was one.
NTEST_IMPL bool json_notes(Out &out, const Note *note, char *text,
                           size_t room) {
  if (note == nullptr) {
    return false;
  }
  if (json_notes(out, note->up, text, room)) {
    out << ',';
  }
  out << "{\"file\":";
  json(out, note->file);
  out << ",\"line\":" << note->line << ",\"text\":";
  Out values(text, room, 0);
  for (size_t i = 0; i < note->count; ++i) {
    values.value(note->values[i], false);
  }
  json(out, text, values.size);
  out << '}';
  return true;
}

// The notes of a thread, outermost first.
NTEST_IMPL void notes(Out &out, const Note *note) {
  if (note == nullptr) {
    return;
  }
  notes(out, note->up);
  out << note->file << ':' << note->line << ": note: ";
  for (size_t i = 0; i < note->count; ++i) {
    out.value(note->values[i], false);
  }
  out << '\n';
}

NTEST_IMPL void report(const char *file, int line, const char *what,
                       const Value *a, const Value *b) {
  count(checks);
  count(running.failures);
  char buffer[2048];
  Out out(buffer, sizeof buffer, 1);
  const bool in_test = load(running.test) != nullptr;
  if (running.json) {
    char text[1024];
    Out failed(text, sizeof text, 0);
    what_failed(failed, what, a, b);
    record(out, "failure", in_test ? running.name : nullptr);
    place(out, file, line);
    repetition(out);
    out << ",\"text\":";
    json(out, text, failed.size);
    out << ",\"notes\":[";
    json_notes(out, platform::note(), text, sizeof text);
    out << "]}\n";
    out.flush();
    return;
  }
  out << file << ':' << line << ": error: ";
  what_failed(out, what, a, b);
  if (in_test) {
    out << " [test " << running.name << ']';
  }
  out << '\n';
  notes(out, platform::note());
  out.flush();
}

NTEST_OUTLINE void fail(const char *file, int line, const char *what) {
  report(file, line, what, nullptr, nullptr);
}

NTEST_OUTLINE void fail(const char *file, int line, const char *what,
                        const Value &a, const Value &b) {
  report(file, line, what, &a, &b);
}

NTEST_OUTLINE void skip(const char *why) {
  const char *kept = nullptr;
  if (why != nullptr) {
    size_t i = 0;
    while (i < max_why && why[i] != '\0') {
      running.why_text[i] = why[i];
      ++i;
    }
    running.why_text[i] = '\0';
    kept = running.why_text;
  }
  store(running.why, kept);
  store(running.skipped, true);
}

NTEST_OUTLINE bool stopped() {
  return load(running.failures) != 0 || load(running.skipped);
}

NTEST_OUTLINE bool same(const char *a, const char *b) {
  return a == nullptr || b == nullptr ? a == b : equal(a, b);
}

NTEST_OUTLINE Note::Note(const char *at, int on, const Value *v, size_t n)
    : file(at), line(on), values(v), count(n), up(platform::note()) {
  platform::set_note(this);
}

NTEST_OUTLINE Note::~Note() { platform::set_note(up); }

// The tests sorted by before, stably: a merge sort of the list.
NTEST_IMPL Case *sort(Case *list, bool (*before)(const Case &, const Case &)) {
  if (list == nullptr || list->next == nullptr) {
    return list;
  }
  Case *middle = list;
  for (Case *end = list->next; end != nullptr && end->next != nullptr;
       end = end->next->next) {
    middle = middle->next;
  }
  Case *b = sort(middle->next, before);
  middle->next = nullptr;
  Case *a = sort(list, before);
  Case *sorted = nullptr, **tail = &sorted;
  while (a != nullptr && b != nullptr) {
    Case *&least = before(*b, *a) ? b : a;
    *tail = least;
    tail = &least->next;
    least = least->next;
  }
  *tail = a != nullptr ? a : b;
  return sorted;
}
NTEST_IMPL void sort(bool (*before)(const Case &, const Case &)) {
  first_case = sort(first_case, before);
  for (Case *c = first_case; c != nullptr; c = c->next) {
    last_case = c;
  }
}
NTEST_IMPL bool by_key(const Case &a, const Case &b) { return a.key < b.key; }
NTEST_IMPL bool by_name(const Case &a, const Case &b) {
  char x[max_name + 1], y[max_name + 1];
  const auto *p = reinterpret_cast<const unsigned char *>(name(a, x));
  const auto *q = reinterpret_cast<const unsigned char *>(name(b, y));
  while (*p != '\0' && *p == *q) {
    ++p;
    ++q;
  }
  return *p < *q;
}

// splitmix64: --shuffle's order.
NTEST_IMPL uint64_t next_random(uint64_t &state) {
  uint64_t z = state += 0x9e3779b97f4a7c15u;
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
  return z ^ (z >> 31);
}

struct Options {
  const char *include[max_patterns], *exclude[max_patterns];
  int includes, excludes;
  uint64_t repeat, seed;
  bool list, shuffle, seeded, fail_fast, json;
  bool named;    // by --run or --run-stdin
  int verbosity; // 0 quiet, 1, 2 verbose
};

// Decimal digits as a number; false when there are none, or others, or
// more than a uint64_t holds.
NTEST_IMPL bool number(const char *text, uint64_t &value) {
  value = 0;
  if (*text == '\0') {
    return false;
  }
  for (; *text != '\0'; ++text) {
    if (*text < '0' || *text > '9') {
      return false;
    }
    const auto digit = static_cast<uint64_t>(*text - '0');
    if (value > (~uint64_t{0} - digit) / 10) {
      return false;
    }
    value = value * 10 + digit;
  }
  return true;
}

NTEST_IMPL void usage(Out &out, const char *program) {
  out << "usage: " << program
      << " [options] [REGEX...]\n"
         "  REGEX               run the tests whose name it matches (any "
         "of them; all\n"
         "                      tests without one)\n"
         "  -x, --exclude REGEX not the tests it matches\n"
         "  --run NAME          run the test of exactly NAME (repeatable)\n"
         "  --run-stdin         run the tests named by the lines of standard "
         "input\n"
         "  --list              the names of the tests selected, one per "
         "line\n"
         "  --json              JSON lines on stdout, of --list and of a run\n"
         "  --repeat N          run the selection N times\n"
         "  --shuffle[=SEED]    in random order, of SEED\n"
         "  --fail-fast         stop after the first test that fails\n"
         "  -q, --quiet         failures and the summary only\n"
         "  -v, --verbose       a line as each test starts and ends\n"
         "  -h, --help          this\n";
}

// A usage error: why, the usage, on stderr; 2.
NTEST_IMPL int refuse(const char *program, const char *why, const char *what) {
  char buffer[1024];
  Out out(buffer, sizeof buffer, 2);
  out << "ntest: " << why << what << '\n';
  usage(out, program);
  out.flush();
  return 2;
}

// The value of option arg, of its long and short names, as the next
// argument or after =: 1, -1 when it has none, 0 when arg is another.
NTEST_IMPL int value_of(const char *arg, const char *long_name,
                        const char *short_name, int argc, char **argv, int &i,
                        const char *&value) {
  if (equal(arg, long_name) ||
      (short_name != nullptr && equal(arg, short_name))) {
    if (i + 1 >= argc) {
      return -1;
    }
    value = argv[++i];
    return 1;
  }
  const char *p = long_name;
  while (*p != '\0' && *p == *arg) {
    ++p;
    ++arg;
  }
  if (*p != '\0' || *arg != '=') {
    return 0;
  }
  value = arg + 1;
  return 1;
}

// The test whose name is n bytes of wanted (its first max_name), marked
// selected; false when there is none.
NTEST_IMPL bool select_named(const char *wanted, size_t n) {
  if (n > max_name) {
    n = max_name;
  }
  for (Case *c = first_case; c != nullptr; c = c->next) {
    char text[max_name + 1];
    name(*c, text);
    size_t i = 0;
    while (i < n && text[i] != '\0' && text[i] == wanted[i]) {
      ++i;
    }
    if (i == n && text[n] == '\0') {
      c->selected = true;
      return true;
    }
  }
  return false;
}

// A name no test has: on stderr; 2.
NTEST_IMPL int unnamed(const char *wanted, size_t n) {
  char buffer[max_name + 64];
  Out out(buffer, sizeof buffer, 2);
  out << "ntest: no test named \"";
  out.write(wanted, n);
  out << "\"\n";
  out.flush();
  return 2;
}

// A line of --run-stdin, kept bytes of it (of total): its trailing \r
// dropped, the test it names selected; empty, none. -1, else 2.
NTEST_IMPL int named_line(const char *line, size_t kept, size_t total) {
  if (kept == total && kept > 0 && line[kept - 1] == '\r') {
    --kept;
  }
  if (kept == 0 || select_named(line, kept)) {
    return -1;
  }
  return unnamed(line, kept);
}

// --run-stdin: the tests named by the lines of standard input, selected;
// -1, else the exit status.
NTEST_IMPL int select_input() {
  char chunk[512], line[max_name + 1];
  size_t kept = 0, total = 0;
  for (;;) {
    const long got = platform::read(chunk, sizeof chunk);
    if (got < 0) {
      char buffer[128];
      Out out(buffer, sizeof buffer, 2);
      out << "ntest: --run-stdin: standard input cannot be read\n";
      out.flush();
      return 2;
    }
    if (got == 0) {
      return named_line(line, kept, total);
    }
    for (long i = 0; i < got; ++i) {
      if (chunk[i] != '\n') {
        if (kept < sizeof line) {
          line[kept++] = chunk[i];
        }
        ++total;
        continue;
      }
      if (const int status = named_line(line, kept, total); status >= 0) {
        return status;
      }
      kept = total = 0;
    }
  }
}

// The options of the command line; -1 to run, else the exit status.
NTEST_IMPL int parse(int argc, char **argv, const char *program, Options &o) {
  bool options = true;
  for (int i = 1; i < argc; ++i) {
    const char *arg = argv[i], *value = nullptr;
    if (!options || arg[0] != '-' || arg[1] == '\0') {
      if (o.includes == max_patterns) {
        return refuse(program, "more than 32 REGEX", "");
      }
      o.include[o.includes++] = arg;
      continue;
    }
    int found = value_of(arg, "--exclude", "-x", argc, argv, i, value);
    if (found == 1) {
      if (o.excludes == max_patterns) {
        return refuse(program, "more than 32 --exclude", "");
      }
      o.exclude[o.excludes++] = value;
      continue;
    }
    if (found == 0) {
      found = value_of(arg, "--repeat", nullptr, argc, argv, i, value);
      if (found == 1 && number(value, o.repeat) && o.repeat > 0) {
        continue;
      }
      if (found != 0) {
        return refuse(program, "--repeat needs a number, 1 or more: ",
                      found == 1 ? value : "none");
      }
    } else {
      return refuse(program, "--exclude needs a REGEX", "");
    }
    found = value_of(arg, "--run", nullptr, argc, argv, i, value);
    if (found == 1) {
      o.named = true;
      if (!select_named(value, length(value))) {
        return unnamed(value, length(value));
      }
      continue;
    }
    if (found != 0) {
      return refuse(program, "--run needs a NAME", "");
    }
    if (equal(arg, "--")) {
      options = false;
    } else if (equal(arg, "--run-stdin")) {
      o.named = true;
      if (const int status = select_input(); status >= 0) {
        return status;
      }
    } else if (equal(arg, "--list")) {
      o.list = true;
    } else if (equal(arg, "--json")) {
      o.json = true;
    } else if (equal(arg, "--shuffle")) {
      o.shuffle = true;
    } else if (value_of(arg, "--shuffle", nullptr, 0, argv, i, value) == 1) {
      if (!number(value, o.seed)) {
        return refuse(program, "--shuffle's SEED is a number: ", value);
      }
      o.shuffle = o.seeded = true;
    } else if (equal(arg, "--fail-fast")) {
      o.fail_fast = true;
    } else if (equal(arg, "--quiet") || equal(arg, "-q")) {
      o.verbosity = 0;
    } else if (equal(arg, "--verbose") || equal(arg, "-v")) {
      o.verbosity = 2;
    } else if (equal(arg, "--help") || equal(arg, "-h")) {
      char buffer[1024];
      Out out(buffer, sizeof buffer, 1);
      usage(out, program);
      out.flush();
      return 0;
    } else {
      return refuse(program, "unknown option ", arg);
    }
  }
  for (int i = 0; i < o.includes + o.excludes; ++i) {
    const char *pattern =
        i < o.includes ? o.include[i] : o.exclude[i - o.includes];
    size_t at = 0;
    if (const char *why = regex_error(pattern, &at)) {
      char buffer[1024];
      Out out(buffer, sizeof buffer, 2);
      out << "ntest: bad regex: " << pattern << "\n                  ";
      for (size_t k = 0; k < at; ++k) {
        out << ' ';
      }
      out << "^ " << why << '\n';
      out.flush();
      return 2;
    }
  }
  return -1;
}

// Milliseconds of ns, to the microsecond: 1.250 ms.
NTEST_IMPL void milliseconds(Out &out, uint64_t ns) {
  const uint64_t us = ns / 1000;
  out << us / 1000 << '.' << static_cast<char>('0' + us % 1000 / 100)
      << static_cast<char>('0' + us % 100 / 10)
      << static_cast<char>('0' + us % 10) << " ms";
}

NTEST_IMPL void counted(Out &out, size_t n, const char *one,
                        const char *several) {
  out << n << ' ' << (n == 1 ? one : several);
}

enum Result { passed_, failed_, skipped_ };

NTEST_IMPL Result run_one(const Case &c, const Options &o, bool timed) {
  name(c, running.name);
  store(running.failures, size_t{0});
  store(running.skipped, false);
  store(running.why, static_cast<const char *>(nullptr));
  store(running.test, &c);
  char buffer[2048];
  Out out(buffer, sizeof buffer, 1);
  if (o.json) {
    record(out, "start", running.name);
    place(out, c.file, c.line);
    repetition(out);
    out << "}\n";
    out.flush();
  } else if (o.verbosity == 2) {
    out << "RUN " << running.name << '\n';
    out.flush();
  }
  const size_t before = load(checks);
  const uint64_t start = timed ? platform::now_ns() : 0;
  if (c.guard == nullptr) {
    c.function();
  } else if (!c.guard(c.function)) {
    fail(c.file, c.line, "uncaught exception");
  }
  const uint64_t ns = timed ? platform::now_ns() - start : 0;
  store(running.test, static_cast<const Case *>(nullptr));
  const Result result = load(running.failures) != 0 ? failed_
                        : load(running.skipped)     ? skipped_
                                                    : passed_;
  if (o.json) {
    record(out, "end", running.name);
    repetition(out);
    out << ",\"outcome\":\""
        << (result == failed_    ? "failed"
            : result == skipped_ ? "skipped"
                                 : "passed")
        << '"';
    const char *why = load(running.why);
    if (result == skipped_ && why != nullptr) {
      out << ",\"why\":";
      json(out, why);
    }
    out << ",\"checks\":" << load(checks) - before;
    if (timed) {
      out << ",\"ns\":" << ns;
    }
    out << "}\n";
    out.flush();
    return result;
  }
  if (result == failed_ || o.verbosity == 2 ||
      (result == skipped_ && o.verbosity == 1)) {
    out << (result == failed_    ? "FAILED "
            : result == skipped_ ? "SKIPPED "
                                 : "PASSED ")
        << running.name;
    const char *why = load(running.why);
    if (result == skipped_ && why != nullptr) {
      out << ": " << why;
    }
    if (o.verbosity == 2 && timed) {
      out << " (";
      milliseconds(out, ns);
      out << ')';
    }
    out << '\n';
    out.flush();
  }
  return result;
}

} // namespace detail

NTEST_OUTLINE Case::Case(const char *title, const char *at, int on,
                         void (*body)(), bool (*call)(void (*)()),
                         const char *list)
    : name(title), file(at), line(on), function(body), guard(call), types(list),
      type(-1), next(nullptr), order(detail::cases++), key(0), selected(false) {
  if (detail::last_case != nullptr) {
    detail::last_case->next = this;
  } else {
    detail::first_case = this;
  }
  detail::last_case = this;
}

NTEST_OUTLINE int run(int argc, char **argv) {
  using namespace detail;
  if (argv == nullptr || argc < 0) {
    argc = 0;
  }
  const char *program = argc > 0 && argv[0] != nullptr ? argv[0] : "test";
  Options o{};
  o.repeat = 1;
  o.verbosity = 1;
  for (Case *c = first_case; c != nullptr; c = c->next) {
    c->selected = false; // --run marks those it names
  }
  if (const int status = parse(argc, argv, program, o); status >= 0) {
    return status;
  }
  char buffer[1024], errors[1024];
  Out out(buffer, sizeof buffer, 1), error(errors, sizeof errors, 2);

  // In the order registered, then by name: two tests of one name are
  // adjacent, the first registered first.
  for (Case *c = first_case; c != nullptr; c = c->next) {
    c->key = c->order;
  }
  sort(by_key);
  sort(by_name);
  bool twice = false;
  for (const Case *c = first_case; c != nullptr && c->next != nullptr;
       c = c->next) {
    char x[max_name + 1], y[max_name + 1];
    if (equal(name(*c, x), name(*c->next, y))) {
      error << c->next->file << ':' << c->next->line << ": error: test \"" << x
            << "\" defined again (first at " << c->file << ':' << c->line
            << ")\n";
      twice = true;
    }
  }
  sort(by_key);
  if (twice) {
    error.flush();
    return 2;
  }

  size_t selected = 0;
  for (Case *c = first_case; c != nullptr; c = c->next) {
    char text[max_name + 1];
    name(*c, text);
    c->selected = c->selected || (o.includes == 0 && !o.named);
    for (int i = 0; i < o.includes + o.excludes; ++i) {
      const bool include = i < o.includes;
      if (c->selected == include) {
        continue; // in already, or out
      }
      const char *pattern = include ? o.include[i] : o.exclude[i - o.includes];
      const int found = regex_search(pattern, text);
      if (found < 0) {
        error << "ntest: regex \"" << pattern << "\" took more than "
              << regex::max_steps << " steps or " << regex::max_depth
              << " nested calls on \"" << text << "\"\n";
        error.flush();
        return 2;
      }
      if (found == 1) {
        c->selected = include;
      }
    }
    selected += c->selected ? 1 : 0;
  }
  if (selected == 0) {
    error << (first_case == nullptr ? "ntest: no tests\n"
                                    : "ntest: no test matches\n");
    error.flush();
    return 2;
  }
  if (o.list) {
    if (o.json) {
      out << "{\"ntest\":1}\n";
    }
    for (const Case *c = first_case; c != nullptr; c = c->next) {
      if (c->selected && o.json) {
        char text[max_name + 1];
        record(out, "test", name(*c, text));
        place(out, c->file, c->line);
        out << "}\n";
      } else if (c->selected) {
        name(*c, out);
        out << '\n';
      }
    }
    out.flush();
    return 0;
  }

  const bool timed = platform::now_ns() != 0;
  uint64_t state = o.seed;
  if (o.shuffle && !o.seeded) {
    state = o.seed = timed ? platform::now_ns() / 1000 % 1000000 : 1;
  }
  running.json = o.json;
  running.repeated = o.repeat > 1;
  if (o.json) {
    out << "{\"ntest\":1}\n";
    if (o.shuffle) {
      out << "{\"seed\":" << o.seed << "}\n";
    }
    out.flush();
  } else if (o.shuffle && o.verbosity > 0) {
    out << "shuffle seed " << o.seed << '\n';
    out.flush();
  }
  store(checks, size_t{0});
  size_t tests = 0, counts[3] = {0, 0, 0};
  bool halted = false;
  const uint64_t start = timed ? platform::now_ns() : 0;
  for (uint64_t r = 0; r < o.repeat && !halted; ++r) {
    running.repetition = r;
    if (o.shuffle) {
      for (Case *c = first_case; c != nullptr; c = c->next) {
        c->key = next_random(state);
      }
      sort(by_key);
    }
    for (const Case *c = first_case; c != nullptr && !halted; c = c->next) {
      if (c->selected) {
        const Result result = run_one(*c, o, timed);
        ++tests;
        ++counts[result];
        halted = result == failed_ && o.fail_fast;
      }
    }
  }
  const uint64_t ns = timed ? platform::now_ns() - start : 0;
  if (o.shuffle) {
    for (Case *c = first_case; c != nullptr; c = c->next) {
      c->key = c->order;
    }
    sort(by_key);
  }

  if (o.json) {
    out << "{\"tests\":" << tests << ",\"passed\":" << counts[passed_]
        << ",\"failed\":" << counts[failed_]
        << ",\"skipped\":" << counts[skipped_]
        << ",\"checks\":" << load(checks);
    if (timed) {
      out << ",\"ns\":" << ns;
    }
    if (o.shuffle) {
      out << ",\"seed\":" << o.seed;
    }
    if (halted) {
      out << ",\"stopped\":true";
    }
    out << "}\n";
    out.flush();
    running.json = false;
    return counts[failed_] != 0 ? 1 : 0;
  }
  if (halted && o.verbosity > 0) {
    out << "stopped after the first failure (--fail-fast)\n";
  }
  counted(out, tests, "test", "tests");
  out << ", " << counts[passed_] << " passed, " << counts[failed_]
      << " failed, " << counts[skipped_] << " skipped, ";
  counted(out, load(checks), "check", "checks");
  if (timed) {
    out << ", ";
    milliseconds(out, ns);
  }
  if (o.shuffle) {
    out << ", seed " << o.seed;
  }
  out << '\n';
  out.flush();
  return counts[failed_] != 0 ? 1 : 0;
}

} // namespace NTEST_ABI
} // namespace ntest

#endif
