// RiscOS-64 (recipes/abiword, boost/version.hpp says why): std::bind, with
// the placeholders _1, _2... in the global namespace as Boost has them.
#pragma once
#include <functional>
namespace boost {
using std::bind;
}
using namespace std::placeholders;
