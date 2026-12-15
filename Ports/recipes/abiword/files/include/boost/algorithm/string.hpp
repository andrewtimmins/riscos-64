// RiscOS-64 (recipes/abiword, boost/version.hpp says why): split() with
// is_any_of(), as Boost has them, for a container of strings.
#pragma once
#include <string>
namespace boost {
struct is_any_of_t {
  std::string chars;
  bool operator()(char c) const { return chars.find(c) != std::string::npos; }
};
inline is_any_of_t is_any_of(const std::string &s) { return is_any_of_t{s}; }
template <class C, class P> C &split(C &out, const std::string &in, P pred) {
  out.clear();
  std::string cur;
  for (char c : in) {
    if (pred(c)) { out.push_back(cur); cur.clear(); }
    else cur += c;
  }
  out.push_back(cur);
  return out;
}
}
