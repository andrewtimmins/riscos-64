/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* The parts of IPv6 (c.nd6, c.icmp6) a host test that builds c.ip6, c.socket
 * and the protocols in does not need, as stubs (Doc.Plans.IPv6). */

void     nd6_ifup(ifnet_t *ifp) { (void)ifp; }
void     nd6_ifdown(ifnet_t *ifp) { (void)ifp; }
void     nd6_input(ifnet_t *ifp, pkt_t *p, const in6_t *s, const in6_t *d, size_t o, size_t l,
                   unsigned h)
{ (void)ifp; (void)s; (void)d; (void)o; (void)l; (void)h; pkt_free(p); }
int      nd6_output(ifnet_t *ifp, const in6_t *nh, pkt_t *p) { (void)ifp; (void)nh; pkt_free(p); return 0; }
void     nd6_dhcp6_input(ifnet_t *ifp, const uint8_t *m, size_t l) { (void)ifp; (void)m; (void)l; }
void     icmp6_input(ifnet_t *ifp, pkt_t *p, const in6_t *s, const in6_t *d, size_t o)
{ (void)ifp; (void)s; (void)d; (void)o; pkt_free(p); }
void     icmp6_error(pkt_t *p, size_t o, unsigned t, unsigned c, uint32_t pa)
{ (void)o; (void)t; (void)c; (void)pa; pkt_free(p); }
void     mld_report(ifnet_t *ifp, const in6_t *g, bool l) { (void)ifp; (void)g; (void)l; }
void     inet_log(const char *t) { (void)t; }
uint64_t inet_random(void) { static uint64_t x = 88172645463325252ull; x ^= x << 13; x ^= x >> 7; x ^= x << 17; return x; }
