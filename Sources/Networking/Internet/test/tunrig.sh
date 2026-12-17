#!/bin/sh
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
#
# tunrig.sh up|down|shape RTT_MS LOSS_PCT [ecn]|far up|down|farrun ARGS...|run ARGS...
#
# The interop rig for tunpeer (Doc.Plans.NetworkStack): a network
# namespace "tcptun" holding a TUN device tun0, Linux at 10.77.0.1/24 and
# tunpeer (this module's TCP) at 10.77.0.2.  Nothing outside the namespace
# changes.  "shape" puts netem on tun0 (the delay is the whole round trip,
# on Linux's sending; the loss both ways, the inbound part by nftables).
# "shape RTT LOSS ecn" marks CE (netem's ecn) instead of dropping ECT
# packets, and has Linux ask for ECN.  "far up|down" adds a second
# namespace "tcpfar" (10.78.0.2) behind Linux over a veth with an MTU of
# 1280, Linux forwarding: what this TCP sends there meets Linux's ICMP
# fragmentation needed (path MTU discovery's interop).
# "run" runs a command in the namespace as the calling user.
NS=tcptun
U=$(id -un)
case "$1" in
up)
  sudo ip netns add $NS
  sudo ip netns exec $NS ip link set lo up
  sudo ip netns exec $NS ip tuntap add dev tun0 mode tun user "$U"
  sudo ip netns exec $NS ip addr add 10.77.0.1/24 dev tun0
  sudo ip netns exec $NS ip link set tun0 txqueuelen 10000 up
  ;;
down)
  sudo ip netns del $NS
  ;;
shape)
  sudo ip netns exec $NS tc qdisc del dev tun0 root 2>/dev/null
  sudo ip netns exec $NS nft delete table inet lossy 2>/dev/null
  [ "$2" = 0 ] && [ "$3" = 0 ] && exit 0
  if [ "$4" = ecn ]; then
    sudo ip netns exec $NS sysctl -qw net.ipv4.tcp_ecn=1
    sudo ip netns exec $NS tc qdisc add dev tun0 root netem delay "${2}ms" loss "${3}%" ecn limit 100000
    exit 0
  fi
  sudo ip netns exec $NS sysctl -qw net.ipv4.tcp_ecn=2
  sudo ip netns exec $NS tc qdisc add dev tun0 root netem delay "${2}ms" loss "${3}%" limit 100000
  if [ "$3" != 0 ]; then
    P=$(awk "BEGIN { print int($3 * 100) }")
    sudo ip netns exec $NS nft add table inet lossy
    sudo ip netns exec $NS nft "add chain inet lossy in { type filter hook input priority 0; }"
    sudo ip netns exec $NS nft add rule inet lossy in iifname tun0 numgen random mod 10000 \< "$P" drop
  fi
  ;;
far)
  if [ "$2" = up ]; then
    sudo ip netns add tcpfar
    sudo ip netns exec tcpfar ip link set lo up
    sudo ip link add vfar0 netns $NS type veth peer name vfar1 netns tcpfar
    sudo ip netns exec $NS ip addr add 10.78.0.1/24 dev vfar0
    sudo ip netns exec $NS ip link set vfar0 mtu 1280 up
    sudo ip netns exec tcpfar ip addr add 10.78.0.2/24 dev vfar1
    sudo ip netns exec tcpfar ip link set vfar1 mtu 1500 up   # its MSS says 1460: only the hop is narrow
    sudo ip netns exec tcpfar ip route add default via 10.78.0.1
    sudo ip netns exec $NS sysctl -qw net.ipv4.ip_forward=1
  else
    sudo ip netns del tcpfar
  fi
  ;;
farrun)
  shift
  sudo ip netns exec tcpfar sudo -u "$U" "$@"
  ;;
run)
  shift
  sudo ip netns exec $NS sudo -u "$U" "$@"
  ;;
root)
  shift
  sudo ip netns exec $NS "$@"
  ;;
*)
  echo "usage: tunrig.sh up|down|shape RTT LOSS [ecn]|far up|down|farrun CMD...|run CMD...|root CMD..." >&2
  exit 2
  ;;
esac
