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

/* unit.c: PhoneLink's protocol core on this computer, without a phone:
 * the JSON reader and writer, SHA-256 against FIPS 180-4's vectors, the
 * identities, the second identity's checks, pairing (both directions,
 * the timestamp window, the lapse), the gate that keeps an unpaired
 * device to pairing, each plugin's packets in and out, and the file
 * name rules. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "json.h"
#include "kdc.h"

static int failed, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static char sent[16][4096];
static int  nsent;

static void capture(kdc_link_t *l, const char *line, size_t len)
{
  (void)l;
  if (nsent < 16) {
    snprintf(sent[nsent], sizeof sent[nsent], "%.*s", (int)len, line);
    nsent++;
  }
}

static jv_t *last_sent(void)
{
  return nsent > 0 ? json_parse(sent[nsent - 1], strlen(sent[nsent - 1])) : NULL;
}

static void hex(const uint8_t *h, size_t n, char *out)
{
  for (size_t i = 0; i < n; i++)
    sprintf(out + i * 2, "%02x", h[i]);
}

static void test_json(void)
{
  const char *t = "{\"a\": [1, 2.5, -3e2, true, false, null], \"s\": \"x\\\"y\\u00e9\\ud83d\\ude00\\n\","
                  " \"big\": 1733420000123, \"o\": {}, \"t\": \"1733420000124\"}";
  jv_t       *v = json_parse(t, strlen(t)), *a;
  jw_t        w;
  char       *out;
  size_t      n;

  CHECK(v != NULL);
  a = json_get(v, "a");
  CHECK(json_count(a) == 6);
  CHECK(a->child->i == 1 && a->child->next->i == 2 && a->child->next->next->i == -300);
  CHECK(strcmp(json_str(v, "s", ""), "x\"y\xc3\xa9\xf0\x9f\x98\x80\n") == 0);
  CHECK(json_int(v, "big", 0) == 1733420000123LL);
  CHECK(json_int(v, "t", 0) == 1733420000124LL);        /* a time as a string */
  CHECK(json_get(v, "o")->type == J_OBJ && json_count(json_get(v, "o")) == 0);
  json_free(v);
  CHECK(json_parse("{\"a\":1,}", 8) == NULL);
  CHECK(json_parse("[1 2]", 5) == NULL);
  CHECK(json_parse("\"\x01\"", 3) == NULL);
  CHECK(json_parse("{} x", 4) == NULL);
  {
    char deep[80];
    memset(deep, '[', 40);
    memset(deep + 40, ']', 40);
    CHECK(json_parse(deep, 80) == NULL);                 /* deeper than 32 */
  }
  jw_init(&w);
  jw_obj(&w);
  jw_key(&w, "k");
  jw_str(&w, "a\"b\\c\n\x01");
  jw_key(&w, "l");
  jw_arr(&w);
  jw_int(&w, -5);
  jw_bool(&w, true);
  jw_null(&w);
  jw_end_arr(&w);
  jw_key(&w, "e");
  jw_obj(&w);
  jw_end_obj(&w);
  jw_end_obj(&w);
  out = jw_done(&w, &n);
  CHECK(out != NULL && strcmp(out, "{\"k\":\"a\\\"b\\\\c\\n\\u0001\",\"l\":[-5,true,null],\"e\":{}}") == 0);
  v = json_parse(out, n);
  CHECK(v != NULL && strcmp(json_str(v, "k", ""), "a\"b\\c\n\x01") == 0);
  json_free(v);
  free(out);
}

static void test_sha256(void)
{
  uint8_t h[32];
  char    s[65];
  char   *million = malloc(1000000);

  kdc_sha256("abc", 3, h);
  hex(h, 32, s);
  CHECK(strcmp(s, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
  kdc_sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, h);
  hex(h, 32, s);
  CHECK(strcmp(s, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0);
  memset(million, 'a', 1000000);
  kdc_sha256(million, 1000000, h);
  hex(h, 32, s);
  CHECK(strcmp(s, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0);
  free(million);
}

static kdc_self_t self = { "0123456789abcdef0123456789abcdef", "Test machine", "desktop", 1716, KC_ALL };

static void ready_link(kdc_link_t *l, int protocol)
{
  char line[2048];
  kdc_event_t e;
  static const uint8_t mine[] = { 0x30, 0x02, 0x01, 0x02 }, theirs[] = { 0x30, 0x02, 0x01, 0x01 };

  kdc_link_init(l, &self, capture, NULL);
  snprintf(line, sizeof line,
           "{\"id\":0,\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"phone_0123456789abcdef0123456789ab\","
           "\"protocolVersion\":%d,\"deviceName\":\"Pixel\",\"deviceType\":\"phone\",\"tcpPort\":1716,"
           "\"targetDeviceId\":\"%s\",\"targetProtocolVersion\":8}}",
           protocol, self.id);
  CHECK(kdc_take_identity(l, &self, line, strlen(line)));
  nsent = 0;
  CHECK(kdc_tls_up(l, mine, sizeof mine, theirs, sizeof theirs));
  if (protocol >= 8) {
    jv_t *p = last_sent();
    CHECK(l->state == KL_TLS);
    CHECK(nsent == 1 && p != NULL && strcmp(json_str(json_get(p, "body"), "deviceName", ""), "Test machine") == 0);
    CHECK(json_get(json_get(p, "body"), "tcpPort") == NULL);
    json_free(p);
    snprintf(line, sizeof line,
             "{\"id\":0,\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"phone_0123456789abcdef0123456789ab\","
             "\"protocolVersion\":8,\"deviceName\":\"Pixel 7\",\"deviceType\":\"phone\","
             "\"incomingCapabilities\":[\"kdeconnect.ping\",\"kdeconnect.clipboard\",\"kdeconnect.share.request\","
             "\"kdeconnect.findmyphone.request\",\"kdeconnect.notification.request\",\"kdeconnect.mpris.request\","
             "\"kdeconnect.sms.request\",\"kdeconnect.runcommand\",\"kdeconnect.mousepad.keyboardstate\","
             "\"kdeconnect.battery\"],\"outgoingCapabilities\":[\"kdeconnect.notification\",\"kdeconnect.battery\"]}}");
    CHECK(kdc_receive(l, line, strlen(line), 1000, &e) == KE_READY);
    CHECK(strcmp(l->name, "Pixel 7") == 0);
    CHECK((l->peer_in & (KC_PING | KC_CLIPBOARD | KC_SHARE | KC_FINDMYPHONE)) ==
          (KC_PING | KC_CLIPBOARD | KC_SHARE | KC_FINDMYPHONE));
    CHECK((l->peer_out & (KC_NOTIFICATION | KC_BATTERY)) == (KC_NOTIFICATION | KC_BATTERY));
  }
  CHECK(l->state == KL_READY);
}

static void test_identity(void)
{
  kdc_link_t  l;
  size_t      n;
  char       *s = kdc_identity_udp(&self, &n);
  jv_t       *p, *b;
  kdc_event_t e;

  CHECK(s != NULL && s[n - 1] == '\n' && strchr(s, '\n') == s + n - 1);
  p = json_parse(s, n - 1);
  b = json_get(p, "body");
  CHECK(json_int(p, "id", -1) == 0);
  CHECK(strcmp(json_str(p, "type", ""), "kdeconnect.identity") == 0);
  CHECK(json_int(b, "protocolVersion", 0) == 8 && json_int(b, "tcpPort", 0) == 1716);
  CHECK(json_count(json_get(b, "incomingCapabilities")) > 8);
  json_free(p);
  free(s);
  s = kdc_identity_plain(&self, "abc", 8, &n);
  p = json_parse(s, n - 1);
  CHECK(strcmp(json_str(json_get(p, "body"), "targetDeviceId", ""), "abc") == 0);
  json_free(p);
  free(s);

  CHECK(kdc_valid_id("0123456789abcdef0123456789abcdef"));
  CHECK(!kdc_valid_id("0123456789abcdef0123456789abcde"));     /* 31 */
  CHECK(!kdc_valid_id("0123456789abcdef-0123456789abcdef"));
  kdc_link_init(&l, &self, capture, NULL);
  /* our own echo, another target, a protocol too old */
  s = "{\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"0123456789abcdef0123456789abcdef\",\"protocolVersion\":8}}";
  CHECK(!kdc_take_identity(&l, &self, s, strlen(s)));
  s = "{\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"ffffffffffffffffffffffffffffffff\",\"protocolVersion\":8,\"targetDeviceId\":\"x\"}}";
  CHECK(!kdc_take_identity(&l, &self, s, strlen(s)));
  s = "{\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"ffffffffffffffffffffffffffffffff\",\"protocolVersion\":6}}";
  CHECK(!kdc_take_identity(&l, &self, s, strlen(s)));
  /* 7 takes an id with dashes, and is ready without a second identity */
  s = "{\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"a-b-c\",\"protocolVersion\":7,\"deviceName\":\"Old\"}}";
  CHECK(kdc_take_identity(&l, &self, s, strlen(s)) && l.protocol == 7);
  nsent = 0;
  CHECK(kdc_tls_up(&l, (const uint8_t *)"a", 1, (const uint8_t *)"b", 1) && l.state == KL_READY && nsent == 0);
  kdc_link_free(&l);

  /* a second identity for another device closes the link */
  ready_link(&l, 8);
  kdc_link_free(&l);
  {
    kdc_link_t m;
    char line[300];
    static const uint8_t k[] = { 1 };
    kdc_link_init(&m, &self, capture, NULL);
    snprintf(line, sizeof line, "{\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"%s\",\"protocolVersion\":8}}",
             "phone_0123456789abcdef0123456789ab");
    CHECK(kdc_take_identity(&m, &self, line, strlen(line)));
    CHECK(kdc_tls_up(&m, k, 1, k, 1));
    snprintf(line, sizeof line, "{\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"%s\",\"protocolVersion\":8}}",
             "other_0123456789abcdef0123456789ab");
    CHECK(kdc_receive(&m, line, strlen(line), 0, &e) == KE_CLOSE);
    kdc_link_free(&m);
  }
}

static void test_pairing(void)
{
  kdc_link_t  l;
  kdc_event_t e;
  char        line[300], key[9];
  jv_t       *p;

  /* The verification key: order-independent, timestamp-dependent. */
  kdc_verification_key((const uint8_t *)"\x01\x02", 2, (const uint8_t *)"\x01\x03", 2, 5, key);
  {
    char k2[9];
    uint8_t h[32];
    char    expect[9];
    kdc_verification_key((const uint8_t *)"\x01\x03", 2, (const uint8_t *)"\x01\x02", 2, 5, k2);
    CHECK(strcmp(key, k2) == 0);
    kdc_sha256("\x01\x03\x01\x02" "5", 5, h);       /* the greater first */
    hex(h, 4, expect);
    for (int i = 0; i < 8; i++)
      expect[i] = (char)toupper((unsigned char)expect[i]);
    CHECK(strcmp(key, expect) == 0);
    /* unsigned: 0xEC is the greater, first (the phone's 05/12 case) */
    kdc_verification_key((const uint8_t *)"\x5b", 1, (const uint8_t *)"\xec", 1, 7, k2);
    kdc_sha256("\xec\x5b" "7", 3, h);
    hex(h, 4, expect);
    for (int i = 0; i < 8; i++)
      expect[i] = (char)toupper((unsigned char)expect[i]);
    CHECK(strcmp(k2, expect) == 0);
    /* a key that starts the other is the lesser: the longer first */
    kdc_verification_key((const uint8_t *)"\x51", 1, (const uint8_t *)"\x51\x00", 2, 8, k2);
    kdc_sha256("\x51\x00\x51" "8", 4, h);
    hex(h, 4, expect);
    for (int i = 0; i < 8; i++)
      expect[i] = (char)toupper((unsigned char)expect[i]);
    CHECK(strcmp(k2, expect) == 0);
    kdc_verification_key((const uint8_t *)"\x01\x03", 2, (const uint8_t *)"\x01\x02", 2, 6, k2);
    CHECK(strcmp(key, k2) != 0);
  }

  /* The phone asks; unpaired packets are ignored meanwhile. */
  ready_link(&l, 8);
  snprintf(line, sizeof line, "{\"type\":\"kdeconnect.ping\",\"body\":{}}");
  CHECK(kdc_receive(&l, line, strlen(line), 1000, &e) == KE_NONE);
  snprintf(line, sizeof line, "{\"type\":\"kdeconnect.pair\",\"body\":{\"pair\":true,\"timestamp\":1000}}");
  CHECK(kdc_receive(&l, line, strlen(line), 1010, &e) == KE_PAIR_REQUEST);
  CHECK(l.pair == KP_ASKED && strlen(l.key) == 8);
  nsent = 0;
  CHECK(kdc_pair_answer(&l, true) && l.pair == KP_PAIRED);
  p = last_sent();
  CHECK(json_bool(json_get(p, "body"), "pair", false) == true);
  json_free(p);
  snprintf(line, sizeof line, "{\"type\":\"kdeconnect.ping\",\"body\":{\"message\":\"hi\"}}");
  CHECK(kdc_receive(&l, line, strlen(line), 1000, &e) == KE_PING && strcmp(e.text, "hi") == 0);
  /* unpaired by the phone */
  snprintf(line, sizeof line, "{\"type\":\"kdeconnect.pair\",\"body\":{\"pair\":false}}");
  CHECK(kdc_receive(&l, line, strlen(line), 1000, &e) == KE_UNPAIRED && l.pair == KP_UNPAIRED);
  /* a request from too far away in time is refused */
  nsent = 0;
  snprintf(line, sizeof line, "{\"type\":\"kdeconnect.pair\",\"body\":{\"pair\":true,\"timestamp\":1000}}");
  CHECK(kdc_receive(&l, line, strlen(line), 1000 + 31 * 60, &e) == KE_NONE && l.pair == KP_UNPAIRED);
  p = last_sent();
  CHECK(p != NULL && json_bool(json_get(p, "body"), "pair", true) == false);
  json_free(p);
  /* an unanswered request lapses with a refusal */
  CHECK(kdc_receive(&l, line, strlen(line), 1001, &e) == KE_PAIR_REQUEST);
  CHECK(!kdc_tick(&l, 1001 + 29));
  nsent = 0;
  CHECK(kdc_tick(&l, 1001 + 30) && l.pair == KP_UNPAIRED && nsent == 1);
  /* we ask; the phone accepts */
  nsent = 0;
  CHECK(kdc_pair_request(&l, 2000) && l.pair == KP_REQUESTED);
  p = last_sent();
  CHECK(json_int(json_get(p, "body"), "timestamp", 0) == 2000);
  json_free(p);
  snprintf(line, sizeof line, "{\"type\":\"kdeconnect.pair\",\"body\":{\"pair\":true}}");
  CHECK(kdc_receive(&l, line, strlen(line), 2001, &e) == KE_PAIRED && l.pair == KP_PAIRED);
  kdc_link_free(&l);
}

static void test_plugins(void)
{
  kdc_link_t  l;
  kdc_event_t e;
  const char *s;
  jv_t       *p, *b;

  ready_link(&l, 8);
  kdc_set_trusted(&l, true);

  s = "{\"type\":\"kdeconnect.battery\",\"body\":{\"currentCharge\":82,\"isCharging\":true,\"thresholdEvent\":0}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_BATTERY && l.battery == 82 && l.charging);
  s = "{\"type\":\"kdeconnect.notification\",\"body\":{\"id\":\"0|com.x|1|null|10001\",\"appName\":\"Messages\","
      "\"title\":\"Sam\",\"text\":\"Lunch?\",\"isClearable\":true,\"requestReplyId\":\"r1\",\"actions\":[\"Mark read\"]}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_NOTIFICATION && strcmp(e.text, "0|com.x|1|null|10001") == 0);
  CHECK(strcmp(json_str(e.body, "requestReplyId", ""), "r1") == 0);
  s = "{\"type\":\"kdeconnect.notification\",\"body\":{\"id\":\"n2\",\"isCancel\":true}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_NOTIFICATION_GONE);
  s = "{\"type\":\"kdeconnect.clipboard\",\"body\":{\"content\":\"copied\"}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_CLIPBOARD && strcmp(e.text, "copied") == 0);
  /* clipboard.connect: older than ours, or 0, is ignored */
  nsent = 0;
  CHECK(kdc_send_clipboard(&l, "mine", 5000));
  p = last_sent();
  CHECK(strcmp(json_str(json_get(p, "body"), "content", ""), "mine") == 0);
  json_free(p);
  s = "{\"type\":\"kdeconnect.clipboard.connect\",\"body\":{\"content\":\"old\",\"timestamp\":4000}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_NONE);
  s = "{\"type\":\"kdeconnect.clipboard.connect\",\"body\":{\"content\":\"z\",\"timestamp\":0}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_NONE);
  s = "{\"type\":\"kdeconnect.clipboard.connect\",\"body\":{\"content\":\"new\",\"timestamp\":6000}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_CLIPBOARD && strcmp(e.text, "new") == 0);
  s = "{\"type\":\"kdeconnect.share.request\",\"body\":{\"filename\":\"IMG_1.jpg\"},\"payloadSize\":12345,"
      "\"payloadTransferInfo\":{\"port\":1739}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_SHARE_FILE && e.size == 12345 && e.port == 1739 &&
        strcmp(e.text, "IMG_1.jpg") == 0);
  s = "{\"type\":\"kdeconnect.share.request\",\"body\":{\"url\":\"https://example.org/\"}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_SHARE_URL);
  s = "{\"type\":\"kdeconnect.share.request\",\"body\":{\"text\":\"hello\"}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_SHARE_TEXT);
  s = "{\"type\":\"kdeconnect.findmyphone.request\",\"body\":{}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_FIND_ME);
  s = "{\"type\":\"kdeconnect.mousepad.request\",\"body\":{\"dx\":5.5,\"dy\":-3}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_MOUSE && e.dx == 5 && e.dy == -3);
  s = "{\"type\":\"kdeconnect.mousepad.request\",\"body\":{\"singleclick\":true}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_MOUSE && e.buttons == KM_CLICK);
  s = "{\"type\":\"kdeconnect.mousepad.request\",\"body\":{\"key\":\"\xc3\xa9\",\"shift\":true,\"sendAck\":true}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_KEY && strcmp(e.text, "\xc3\xa9") == 0 && e.mods == KK_SHIFT);
  nsent = 0;
  CHECK(kdc_send_mousepad_echo(&l, &e));
  p = last_sent();
  CHECK(json_bool(json_get(p, "body"), "isAck", false) && json_bool(json_get(p, "body"), "shift", false));
  json_free(p);
  s = "{\"type\":\"kdeconnect.mousepad.request\",\"body\":{\"specialKey\":12}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_KEY && e.special == KS_RETURN);
  s = "{\"type\":\"kdeconnect.runcommand.request\",\"body\":{\"key\":\"lock\"}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_RUN_COMMAND && strcmp(e.text, "lock") == 0);
  s = "{\"type\":\"kdeconnect.mpris\",\"body\":{\"player\":\"VLC\",\"isPlaying\":true}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_MPRIS);
  s = "{\"type\":\"kdeconnect.something.new\",\"body\":{}}";
  CHECK(kdc_receive(&l, s, strlen(s), 0, &e) == KE_NONE);
  CHECK(kdc_receive(&l, "not json", 8, 0, &e) == KE_CLOSE);

  /* out */
  nsent = 0;
  CHECK(kdc_send_share_file(&l, "notes.txt", 42, 1740, 1733420000000LL, false));
  p = last_sent();
  CHECK(p != NULL && json_int(p, "payloadSize", 0) == 42);
  CHECK(json_int(json_get(p, "payloadTransferInfo"), "port", 0) == 1740);
  CHECK(strcmp(json_str(json_get(p, "body"), "filename", ""), "notes.txt") == 0);
  json_free(p);
  {
    static const char *const keys[] = { "lock" }, *const names[] = { "Lock" }, *const cmds[] = { "*Lock" };
    jv_t *list;
    CHECK(kdc_send_commands(&l, keys, names, cmds, 1));
    p = last_sent();
    b = json_get(p, "body");
    list = json_parse(json_str(b, "commandList", ""), strlen(json_str(b, "commandList", "")));
    CHECK(list != NULL && strcmp(json_str(json_get(list, "lock"), "command", ""), "*Lock") == 0);
    json_free(list);
    json_free(p);
  }
  CHECK(kdc_send_sms(&l, "+447700900123", "On my way"));
  p = last_sent();
  CHECK(strcmp(json_str(json_get(json_get(p, "body"), "addresses")->child, "address", ""), "+447700900123") == 0);
  json_free(p);
  CHECK(kdc_send_notification_reply(&l, "r1", "Yes"));
  CHECK(kdc_send_notification_dismiss(&l, "n1"));
  CHECK(kdc_send_ring(&l));
  CHECK(kdc_send_ping(&l, NULL));
  /* a plugin switched off is not sent */
  {
    kdc_self_t off = self;
    const kdc_self_t *was = l.self;
    off.plugins = KC_ALL & ~KC_FINDMYPHONE;
    l.self = &off;
    CHECK(!kdc_send_ring(&l));
    l.self = was;
  }
  /* unpaired: nothing but pairing is sent */
  kdc_set_trusted(&l, false);
  CHECK(!kdc_send_ping(&l, "x"));
  kdc_link_free(&l);
}

static bool fake_exists(const char *name, void *ctx)
{
  (void)ctx;
  return strcmp(name, "a.txt") == 0 || strcmp(name, "a (2).txt") == 0 || strcmp(name, "Makefile") == 0;
}

static void test_names(void)
{
  char out[64];

  kdc_safe_name("../../etc/passwd", out, sizeof out);
  CHECK(strcmp(out, "passwd") == 0);
  kdc_safe_name("..", out, sizeof out);
  CHECK(strcmp(out, "Received") == 0);
  kdc_safe_name("a\x01" "b:c\\d.jpg", out, sizeof out);
  CHECK(strcmp(out, "d.jpg") == 0);
  CHECK(kdc_unique_name("a.txt", fake_exists, NULL, out, sizeof out) && strcmp(out, "a (3).txt") == 0);
  CHECK(kdc_unique_name("Makefile", fake_exists, NULL, out, sizeof out) && strcmp(out, "Makefile (2)") == 0);
  CHECK(kdc_unique_name("b.txt", fake_exists, NULL, out, sizeof out) && strcmp(out, "b.txt") == 0);
}

int main(void)
{
  test_json();
  test_sha256();
  test_identity();
  test_pairing();
  test_plugins();
  test_names();
  printf("PhoneLink unit: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
