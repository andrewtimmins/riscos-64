#!/bin/sh
# install.sh: sets up the RiscOS-64 SDK for Linux where it was unpacked.
#
#   ./install.sh               links riscos64-cc and the rest into
#                              ~/.local/bin, and says what to add to
#                              your shell's start-up file
#   ./install.sh <bindir>      links them into <bindir> instead
#
# The SDK is relocatable: it may live in any folder, and moving it needs
# only this script run again.  Nothing is written outside <bindir>.

set -e
sdk=$(cd "$(dirname "$0")" && pwd)
bindir=${1:-$HOME/.local/bin}

"$sdk/bin/riscos64-cc" --version >/dev/null 2>&1 || {
  echo "install.sh: $sdk/bin/riscos64-cc does not run here (the SDK is for Linux x86-64)" >&2
  exit 1
}
mkdir -p "$bindir"
for f in "$sdk"/bin/riscos64-* "$sdk"/bin/cmhg "$sdk"/bin/resgen "$sdk"/bin/modlink "$sdk"/bin/swigen; do
  ln -sf "$f" "$bindir/$(basename "$f")"
done
echo "The RiscOS-64 SDK is in $sdk; its commands are linked into $bindir."
echo
echo "Add these to your shell's start-up file (~/.profile or ~/.bashrc):"
echo
echo "  export RISCOS64_SDK=$sdk"
case ":$PATH:" in
  *":$bindir:"*) ;;
  *) echo "  export PATH=$bindir:\$PATH" ;;
esac
echo
echo "Then try an example:"
echo
echo "  cp -R $sdk/Examples/Hello ~/hello && cd ~/hello && make"
