// RiscOS-64 (recipes/abiword, boost/version.hpp says why): std::shared_ptr.
#pragma once
#include <memory>
namespace boost {
using std::shared_ptr;
using std::dynamic_pointer_cast;
using std::static_pointer_cast;
using std::const_pointer_cast;
using std::make_shared;
}
