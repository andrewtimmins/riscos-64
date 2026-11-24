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
// libt_cxxrt.so: the shared object half of t_cxxrt.  Each function makes
// the unwinder cross this object's frames: a throw from here, a callback's
// throw through here, and a destructor here that runs on the way out.
#include <stdexcept>
#include <string>

extern "C" int t_cxxrt_cleanups;
int t_cxxrt_cleanups;

namespace {
struct Cleanup {
  ~Cleanup() { ++t_cxxrt_cleanups; }
};
}

void cxxrt_throw(const std::string &what)
{
  Cleanup c;
  throw std::runtime_error(what);
}

int cxxrt_call(int (*fn)(int), int v)
{
  Cleanup c;
  return fn(v) + 1;
}
