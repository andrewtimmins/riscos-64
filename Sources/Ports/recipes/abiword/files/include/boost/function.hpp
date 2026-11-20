// RiscOS-64 (recipes/abiword, boost/version.hpp says why): std::function,
// and Boost's older function2<R, A1, A2> as std::function<R (A1, A2)>.
#pragma once
#include <functional>
namespace boost {
using std::function;
template <class R, class A1, class A2> using function2 = std::function<R(A1, A2)>;
}
