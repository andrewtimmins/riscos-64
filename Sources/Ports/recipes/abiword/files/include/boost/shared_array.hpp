// RiscOS-64 (recipes/abiword, boost/version.hpp says why): shared_array as
// std::shared_ptr<T[]>, the members AbiWord uses.
#pragma once
#include <cstddef>
#include <memory>
namespace boost {
template <class T> class shared_array {
  std::shared_ptr<T[]> p;
public:
  explicit shared_array(T *q = nullptr) : p(q) {}
  T &operator[](std::ptrdiff_t i) const { return p[i]; }
  T *get() const { return p.get(); }
  void reset(T *q = nullptr) { p.reset(q); }
  explicit operator bool() const { return bool(p); }
};
}
