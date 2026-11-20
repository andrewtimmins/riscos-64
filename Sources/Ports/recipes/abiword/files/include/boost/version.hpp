// RiscOS-64 (recipes/abiword): not Boost.  AbiWord uses five small parts
// of Boost, each of which C++17's library has; these headers give
// AbiWord those names, so Boost (not on the build machine) is not needed.
// configure asks only for a version.
#define BOOST_VERSION 106000
#define BOOST_LIB_VERSION "1_60"
