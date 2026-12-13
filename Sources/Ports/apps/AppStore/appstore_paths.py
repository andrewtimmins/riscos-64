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
"""appstore_paths: where the AppStore's applications go (CardImage 2.4).

  $.Apps.Linux, $.Apps.Windows   on the boot disc: <Boot$Dir>.^.Apps.<sub>,
                                 made whole by rostool.  Never a disc name
                                 written here: /ADFS/HardDisc failed on a
                                 FatFS card (12/12/2026).
  $HOME/Apps/Linux, .../Windows  the person's own.

APPSTORE_APPS and APPSTORE_APPSWIN, when set (!AppStore sets the first from
the boot disc), win.
"""
import os
import subprocess

HERE = os.path.dirname(os.path.realpath(__file__))


def boot_apps(sub):
    """$.Apps.<sub> on the boot disc as POSIX names it, or "" if there is
    no rostool or no boot disc."""
    env = os.environ.get({"Linux": "APPSTORE_APPS", "Windows": "APPSTORE_APPSWIN"}.get(sub, ""))
    if env:
        return env
    if sub == "Windows" and os.environ.get("APPSTORE_APPS"):
        return os.path.join(os.path.dirname(os.environ["APPSTORE_APPS"].rstrip("/")), "Windows")
    for t in (os.path.join(HERE, "bin", "rostool"), os.path.join(HERE, "rostool")):
        if os.path.exists(t):
            try:
                r = subprocess.run([t, "posix", "<Boot$Dir>.^.Apps." + sub], capture_output=True, text=True)
                if r.returncode == 0 and r.stdout.strip():
                    return r.stdout.strip()
            except OSError:
                pass
    return ""


def user_apps(sub):
    """The person's own $HOME/Apps/<sub>, or "" without a home."""
    h = os.environ.get("HOME", "")
    return os.path.join(h, "Apps", sub) if h and h != "/" else ""
