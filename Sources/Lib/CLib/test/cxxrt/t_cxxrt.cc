//
// Copyright 2026 RISC OS Developments Ltd
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
// t_cxxrt: the shared C++ runtime (libstdc++.so.6 and libgcc_s.so.1 in
// !Unix.lib) as Debian's C++ programs use it (Doc.Plans.LinuxBinaries 2.6):
// the gnu locale model's ctype table and glibc's masks, which glibc-built
// programs inline; regex, iostreams and locales; and exceptions that cross
// a shared object both ways, found through PT_GNU_EH_FRAME.  Built
// dynamically on the SDK (gmake cxxrttest); run on the board with the
// runtime beside it.  Prints one line per check and "t_cxxrt: n failed".
#include <cstdio>
#include <ctime>
#include <exception>
#include <iomanip>
#include <locale>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

void cxxrt_throw(const std::string &what);
int cxxrt_call(int (*fn)(int), int v);
extern "C" int t_cxxrt_cleanups;

static int failed;
static void check(bool ok, const char *what)
{
  std::printf("%s: %s\n", ok ? "ok" : "FAILED", what);
  if (!ok) ++failed;
}

static int thrower(int v)
{
  if (v > 0) throw v;
  return v;
}

int main()
{
  // ctype<char>: glibc's masks, and a table (Debian programs inline
  // _M_table[c] & mask and call table()).
  const std::ctype<char> &ct = std::use_facet<std::ctype<char>>(std::locale::classic());
  check(std::ctype_base::upper == 0x100 && std::ctype_base::space == 0x2000 &&
        std::ctype_base::blank == 0x0001, "ctype_base masks are glibc's");
  check(ct.table() != nullptr, "ctype<char>::table() is a table");
  check(ct.table() && (ct.table()['A'] & std::ctype_base::upper) &&
        (ct.table()[' '] & std::ctype_base::space) && !(ct.table()['1'] & std::ctype_base::alpha),
        "the table classifies A, space and 1");
  std::locale loc;
  check(std::isspace(' ', loc) && std::isspace('\t', loc) && !std::isspace('x', loc) &&
        std::isalpha('q', loc) && std::isdigit('7', loc) && std::toupper('a', loc) == 'A',
        "isspace(c, loc) and friends");

  // A named locale, as std::locale("") gives under LANG=C.UTF-8.
  bool named = true;
  try {
    std::locale u("C.UTF-8");
    named = std::use_facet<std::numpunct<char>>(u).decimal_point() == '.' &&
            std::use_facet<std::numpunct<wchar_t>>(u).decimal_point() == L'.';
  } catch (...) {
    named = false;
  }
  check(named, "locale(\"C.UTF-8\") with numpunct<char> and <wchar_t>");

  // Wide time formatting through the named locale (_NL_W* items).
  bool wtime = true;
  try {
    std::wostringstream w;
    w.imbue(std::locale("C.UTF-8"));
    std::tm tm{};
    tm.tm_year = 126; tm.tm_mon = 10; tm.tm_mday = 24; tm.tm_wday = 2;
    w << std::put_time(&tm, L"%a %b %d %Y");
    wtime = w.str() == L"Tue Nov 24 2026";
  } catch (...) {
    wtime = false;
  }
  check(wtime, "put_time wide in a named locale");

  // std::regex (ctype and collate underneath).
  std::smatch m;
  std::string s = "abc-123";
  check(std::regex_match(s, m, std::regex("^([a-z]+)-([0-9]+)$")) && m[1] == "abc" && m[2] == "123",
        "std::regex captures");
  check(std::regex_search(std::string("Hello World"), std::regex("world", std::regex::icase)),
        "std::regex icase");

  // iostreams.
  std::ostringstream o;
  o << 3.25 << ' ' << std::hex << 255 << ' ' << std::setw(4) << std::setfill('0') << 7;
  int a = 0; double d = 0; std::string word;
  std::istringstream in("42 2.5 word");
  in >> a >> d >> word;
  check(o.str() == "3.25 ff 0007" && a == 42 && d == 2.5 && word == "word", "iostreams");

  // Exceptions across the shared object.
  bool caught = false;
  t_cxxrt_cleanups = 0;
  try {
    cxxrt_throw("from the library");
  } catch (const std::runtime_error &e) {
    caught = std::string(e.what()) == "from the library";
  }
  check(caught && t_cxxrt_cleanups == 1, "a throw in a shared object caught in the program");
  caught = false;
  try {
    cxxrt_call(thrower, 5);
  } catch (int v) {
    caught = v == 5;
  }
  check(caught && t_cxxrt_cleanups == 2, "a throw through a shared object's frames");
  check(cxxrt_call(thrower, 0) == 1, "no throw, no unwinding");

  // exception_ptr across threads.
  std::exception_ptr ep;
  std::thread t([&] {
    try { throw std::logic_error("thread"); } catch (...) { ep = std::current_exception(); }
  });
  t.join();
  caught = false;
  try {
    if (ep) std::rethrow_exception(ep);
  } catch (const std::logic_error &e) {
    caught = std::string(e.what()) == "thread";
  }
  check(caught, "exception_ptr from a thread");

  std::printf("t_cxxrt: %d failed\n", failed);
  return failed != 0;
}
