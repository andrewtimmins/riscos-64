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

/* proxytest.c: h.proxy's parts with no OS calls (Doc.Plans.Proxy), and
 * h.wol, the magic packet (Doc.Plans.WakeOnLAN). */

#include <stdio.h>
#include <string.h>

#define PROXY_NO_OS
#include "proxy.h"
#include "wol.h"

static int fails;

#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void)
{
  proxy_t p;
  char    buf[200];

  CHECK(proxy_parse("proxy.lan:3128", 8080, &p) && strcmp(p.host, "proxy.lan") == 0 && p.port == 3128);
  CHECK(proxy_parse("http://10.0.0.1:8080/", 1, &p) && strcmp(p.host, "10.0.0.1") == 0 && p.port == 8080);
  CHECK(proxy_parse("socks5h://s.example:1080", 1, &p) && strcmp(p.host, "s.example") == 0 && p.port == 1080);
  CHECK(proxy_parse("proxy", 8080, &p) && strcmp(p.host, "proxy") == 0 && p.port == 8080);
  CHECK(proxy_parse("[fd00::1]:3128", 1, &p) && strcmp(p.host, "[fd00::1]") == 0 && p.port == 3128);
  CHECK(!proxy_parse("user:pw@proxy:3128", 1, &p));
  CHECK(!proxy_parse("proxy:99999", 1, &p));
  CHECK(!proxy_parse("proxy:abc", 1, &p));
  CHECK(!proxy_parse("", 1, &p));
  CHECK(!proxy_parse(":80", 1, &p));

  CHECK(proxy_bypass(NULL, "localhost"));
  CHECK(proxy_bypass("", "127.0.0.5"));
  CHECK(!proxy_bypass("", "example.com"));
  CHECK(proxy_bypass("example.com", "example.com"));
  CHECK(proxy_bypass("example.com", "www.EXAMPLE.com"));
  CHECK(!proxy_bypass("example.com", "badexample.com"));
  CHECK(proxy_bypass(".example.com", "a.example.com"));
  CHECK(proxy_bypass(".example.com", "example.com"));
  CHECK(proxy_bypass("*.example.com", "a.b.example.com"));
  CHECK(!proxy_bypass(".example.com", "example.org"));
  CHECK(proxy_bypass("foo, 192.168.0.0/16 ,bar", "192.168.4.1"));
  CHECK(!proxy_bypass("192.168.0.0/16", "192.169.0.1"));
  CHECK(proxy_bypass("10.1.2.3", "10.1.2.3"));
  CHECK(!proxy_bypass("10.1.2.3", "10.1.2.4"));
  CHECK(proxy_bypass("<local>", "printer"));
  CHECK(!proxy_bypass("<local>", "printer.lan"));
  CHECK(proxy_bypass("*", "anything.example"));
  CHECK(!proxy_bypass("10.0.0.0/8", "10.example.com"));

  CHECK(proxy_connect_text(buf, sizeof buf, "www.example.com", 443) > 0 &&
        strcmp(buf, "CONNECT www.example.com:443 HTTP/1.1\r\nHost: www.example.com:443\r\n\r\n") == 0);
  CHECK(proxy_connect_text(buf, sizeof buf, "fd00::2", 443) > 0 &&
        strncmp(buf, "CONNECT [fd00::2]:443 ", 22) == 0);
  CHECK(proxy_connect_text(buf, 10, "www.example.com", 443) == 0);
  CHECK(proxy_status("HTTP/1.1 200 Connection established\r\n") == 200);
  CHECK(proxy_status("HTTP/1.0 407 Proxy Authentication Required") == 407);
  CHECK(proxy_status("HTTP/2 200") == -1);
  CHECK(proxy_status("SSH-2.0") == -1);

  {
    uint8_t mac[6], other[6], pkt[WOL_PACKET], frame[200];
    CHECK(wol_parse_mac("b8:27:eb:12:34:56", mac) && mac[0] == 0xb8 && mac[5] == 0x56);
    CHECK(wol_parse_mac("B8-27-EB-12-34-56", other) && memcmp(mac, other, 6) == 0);
    CHECK(wol_parse_mac("b827eb123456", other) && memcmp(mac, other, 6) == 0);
    CHECK(!wol_parse_mac("b8:27:eb:12:34", other));
    CHECK(!wol_parse_mac("b8:27:eb:12:34:56:78", other));
    CHECK(!wol_parse_mac("01:00:5e:00:00:01", other));        /* a group address */
    CHECK(!wol_parse_mac("zz:27:eb:12:34:56", other));
    wol_build(mac, pkt);
    CHECK(pkt[0] == 0xFF && pkt[5] == 0xFF && pkt[6] == 0xb8 && pkt[101] == 0x56);
    /* In a UDP datagram to port 9: Ethernet 14, IP 20, UDP 8, then it. */
    memset(frame, 0x11, sizeof frame);
    memset(frame, 0xFF, 6);
    memcpy(frame + 42, pkt, WOL_PACKET);
    CHECK(wol_match(frame, 42 + WOL_PACKET, mac));
    /* Raw &0842, with extra &FF before the six. */
    memset(frame, 0, sizeof frame);
    frame[12] = 0x08; frame[13] = 0x42;
    memset(frame + 14, 0xFF, 3);
    memcpy(frame + 17, pkt, WOL_PACKET);
    CHECK(wol_match(frame, 17 + WOL_PACKET, mac));
    memcpy(other, mac, 6);
    other[5] ^= 1;
    CHECK(!wol_match(frame, 17 + WOL_PACKET, other));
    CHECK(!wol_match(frame, 17 + WOL_PACKET - 1, mac));       /* cut short */
    /* Fifteen copies only. */
    memset(frame, 0, sizeof frame);
    memcpy(frame + 20, pkt, 6 + 15 * 6);
    CHECK(!wol_match(frame, sizeof frame, mac));
    /* Broadcast frames with no packet. */
    memset(frame, 0xFF, sizeof frame);
    CHECK(!wol_match(frame, sizeof frame, mac));
  }

  printf("proxytest: %s (%d failed)\n", fails == 0 ? "all passed" : "FAILED", fails);
  return fails != 0;
}
