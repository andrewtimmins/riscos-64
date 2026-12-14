# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
"""nevership: Tools/card/nevership read (CardImage 2.7), for Tools.cardcheck
and Tools.rk3399 mkvendor.

  kind(path) -> the kind of thing that must never ship ("state",
                "leftover", ...), or None
"""
import os
import re

HERE = os.path.dirname(os.path.realpath(__file__))
_rules = None


def rules(path=None):
    global _rules
    if _rules is None or path:
        r = []
        with open(path or os.path.join(HERE, "nevership"), encoding="utf-8") as f:
            for n, line in enumerate(f, 1):
                line = line.strip()
                if not line or line.startswith("#"):
                    continue
                k, _, expr = line.partition(" ")
                r.append((k, re.compile(expr.strip(), re.I)))
        _rules = r
    return _rules


def kind(path):
    path = path.lstrip("/")
    found = None
    for k, rx in rules():
        if rx.search(path):
            if k == "allow":
                return None
            found = found or k
    return found
