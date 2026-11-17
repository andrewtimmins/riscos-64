#!/bin/sh
# perfset.sh HOST [label]: the timed operations of Sources.Utilities.PerfTest
# on the board, once each, and *Profile over the lot; the lines go to standard
# output, the raw profile to perf-<label>.prof.  Needs PerfTest loaded
# (rd HOST put .../PerfTest RAM::RamDisc0.$.PerfTest FFA; rd HOST cmd "RMLoad ...").
H=$1; L=${2:-run}; HERE=$(dirname "$0"); RD="$HERE/rd $H cmd"
$RD "Profile Start 1000" >/dev/null
$RD "PerfTest Filer"
# A Filer window at a known place, its title bar dragged 600 right and 300 down.
$RD "Filer_OpenDir Resources:\$.Apps 200 1100 700 400" >/dev/null; sleep 2
$RD "PerfTest Drag 500 1120 600 -300 50" | grep -v "^Pointer at"
$RD "PerfTest Drag 1100 820 -599 299 50" | grep -v "^Pointer at"
$RD "Filer_CloseDir Resources:\$.Apps" >/dev/null; sleep 1
$RD "PerfTest Redraw"
$RD "PerfTest Command Cat Resources:\$.Resources" | tail -1
$RD "PerfTest Command Copy FatFS::HardDisc.\$.Perf6M RAM::RamDisc0.\$.Perf6M ~CF" | tail -1
$RD "PerfTest Font Trinity.Medium 10"
$RD "PerfTest Sprite 10"
$RD "PerfTest Edit"
$RD "Profile Report" > "perf-$L.report"
$RD "Profile Report -Raw" > "perf-$L.prof"
head -8 "perf-$L.report"
