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
/* weathertest.c: the weather card's plain C on this computer (c.weather,
 * c.wxcard).  Open-Meteo's replies as captured from its two services on
 * 06/12/2026 (files/, with their HTTP headers: plain, chunked, an error)
 * read; the requests made, with nothing in them but the place's name or
 * its rounded coordinates; the places remembered; the card's words in
 * each state, and its drawing, through a recorder, kept inside the card.
 * The recorder's lists (work/shots/weather-*.txt) are drawn to PNG files
 * by cardrender, to be looked at. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "weather.h"
#include "wxcard.h"

static int failed, checks;

#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static char *load(const char *name, size_t *length)
{
  char   path[200];
  FILE  *f;
  char  *t;
  long   n;

  snprintf(path, sizeof path, "files/%s", name);
  if ((f = fopen(path, "rb")) == NULL) {
    printf("FAIL no fixture %s\n", path);
    failed++;
    return NULL;
  }
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  t = malloc((size_t)n + 1);
  n = (long)fread(t, 1, (size_t)n, f);
  t[n] = 0;
  fclose(f);
  if (length != NULL)
    *length = (size_t)n;
  return t;
}

static bool near(double a, double b)
{
  return a - b < 1e-6 && b - a < 1e-6;
}

/* --- the plain C --------------------------------------------------------------- */

static void typed(void)
{
  char   t[64];
  double lat = 0, lon = 0;

  wx_trim("  Leeds, UK \t", t, sizeof t);
  CHECK(strcmp(t, "Leeds, UK") == 0);
  wx_trim("   ", t, sizeof t);
  CHECK(t[0] == 0);
  CHECK(wx_numbers("51.45,-2.59", &lat, &lon) && near(lat, 51.45) && near(lon, -2.59));
  CHECK(wx_numbers(" 51.51, -0.13 ", &lat, &lon) && near(lat, 51.51) && near(lon, -0.13));
  CHECK(wx_numbers("51.51 -0.13", &lat, &lon) && near(lon, -0.13));
  CHECK(!wx_numbers("Bristol", &lat, &lon));
  CHECK(!wx_numbers("Leeds, UK", &lat, &lon));
  CHECK(!wx_numbers("10 Downing Street", &lat, &lon));
  CHECK(!wx_numbers("51.45", &lat, &lon));
  CHECK(!wx_numbers("91,0", &lat, &lon));
  CHECK(!wx_numbers("0,181", &lat, &lon));
}

static void requests(void)
{
  char r[600];

  CHECK(wx_geocode_request("Bristol", false, r, sizeof r));
  CHECK(strcmp(r, "GET /v1/search?name=Bristol&count=1&language=en&format=json HTTP/1.0\r\n"
                  "Host: geocoding-api.open-meteo.com\r\nUser-Agent: RISC-OS-Pinboard\r\n"
                  "Connection: close\r\n\r\n") == 0);
  /* Open-Meteo finds nothing for "Leeds, UK" and Leeds for "Leeds, GB". */
  CHECK(wx_geocode_request(" Leeds, UK ", false, r, sizeof r) && strstr(r, "?name=Leeds%2C%20GB&") != NULL);
  CHECK(wx_geocode_request("Leeds,uk", false, r, sizeof r) && strstr(r, "?name=Leeds%2C%20GB&") != NULL);
  CHECK(wx_geocode_request("Newport, Wales", false, r, sizeof r) && strstr(r, "?name=Newport%2C%20Wales&") != NULL);
  CHECK(wx_geocode_request("Leeds, UK", true, r, sizeof r) && strstr(r, "?name=Leeds&") != NULL);
  /* The desktop's Latin-1, sent as UTF-8. */
  CHECK(wx_geocode_request("S\xE3o Paulo", false, r, sizeof r) && strstr(r, "?name=S%C3%A3o%20Paulo&") != NULL);
  CHECK(wx_geocode_request("a&b=c", false, r, sizeof r) && strstr(r, "?name=a%26b%3Dc&") != NULL);
  CHECK(!wx_geocode_request("  ", false, r, sizeof r));
  CHECK(!wx_geocode_request(", UK", true, r, sizeof r));
  /* Only the rounded coordinates. */
  wx_forecast_request(51.45523, -2.59665, r, sizeof r);
  CHECK(strcmp(r, "GET /v1/forecast?latitude=51.46&longitude=-2.60&current=temperature_2m,weather_code,is_day"
                  "&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1 HTTP/1.0\r\n"
                  "Host: api.open-meteo.com\r\nUser-Agent: RISC-OS-Pinboard\r\nConnection: close\r\n\r\n") == 0);
  CHECK(strstr(r, "55523") == NULL && strstr(r, "59665") == NULL);
}

static void geocoding(void)
{
  static const struct {
    const char *file;
    int         result;
    const char *name, *region, *country;
    double      lat, lon;
  } cases[] = {
    { "geocode-bristol.http", WX_OK, "Bristol", "England", "United Kingdom", 51.45523, -2.59665 },
    { "geocode-leeds-gb.http", WX_OK, "Leeds", "England", "United Kingdom", 53.79648, -1.54785 },
    { "geocode-paris.http", WX_OK, "Paris", "\xCEle-de-France Region", "France", 48.85341, 2.3488 },
    { "geocode-zurich.http", WX_OK, "Zurich", "Canton of Zurich", "Switzerland", 47.36667, 8.55 },
    { "geocode-saopaulo.http", WX_OK, "S\xE3o Paulo", "S\xE3o Paulo", "Brazil", -23.5475, -46.63611 },
    { "geocode-lodz.http", WX_OK, "Lodz", "L\xF3" "dz Voivodeship", "Poland", 0, 0 },
    { "geocode-none.http", WX_NOT_FOUND, "", "", "", 0, 0 },
  };

  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    size_t     n = 0;
    char      *t = load(cases[i].file, &n), *body;
    int        status = 0;
    wx_place_t p;

    if (t == NULL)
      continue;
    body = wx_http_body(t, n, &status);
    CHECK(body != NULL && status == 200);
    CHECK(wx_geocode_read(body, &p) == cases[i].result);
    if (cases[i].result == WX_OK) {
      if (strcmp(p.name, cases[i].name) != 0)
        printf("%s: name \"%s\"\n", cases[i].file, p.name);
      CHECK(strcmp(p.name, cases[i].name) == 0);
      CHECK(strcmp(p.region, cases[i].region) == 0);
      CHECK(strcmp(p.country, cases[i].country) == 0);
      if (cases[i].lat != 0)
        CHECK(near(p.lat, cases[i].lat) && near(p.lon, cases[i].lon));
    }
    free(t);
  }
  {
    wx_place_t p;
    char       w[200];

    CHECK(wx_geocode_read("{\"results\":[]}", &p) == WX_NOT_FOUND);
    CHECK(wx_geocode_read("{\"error\":true,\"reason\":\"x\"}", &p) == WX_BAD);
    CHECK(wx_geocode_read("<html>", &p) == WX_BAD);
    CHECK(wx_geocode_read("{\"results\":[{\"name\":\"A\\\"B\\u00e9\",\"latitude\":1,\"longitude\":2}]}", &p) == WX_OK &&
          strcmp(p.name, "A\"B\xE9") == 0 && near(p.lat, 1) && near(p.lon, 2));
    snprintf(p.name, sizeof p.name, "Bristol");
    snprintf(p.region, sizeof p.region, "England");
    snprintf(p.country, sizeof p.country, "United Kingdom");
    wx_place_words(&p, w, sizeof w);
    CHECK(strcmp(w, "Bristol, England, United Kingdom") == 0);
    snprintf(p.name, sizeof p.name, "S\xE3o Paulo");
    snprintf(p.region, sizeof p.region, "S\xE3o Paulo");
    snprintf(p.country, sizeof p.country, "Brazil");
    wx_place_words(&p, w, sizeof w);
    CHECK(strcmp(w, "S\xE3o Paulo, Brazil") == 0);
  }
}

static void forecasts(void)
{
  static const struct {
    const char *file;
    int         status, result, temp10, high10, low10, code;
    bool        day;
  } cases[] = {
    { "forecast-bristol.http", 200, WX_OK, 93, 102, 86, 2, false },
    { "forecast-chunked.http", 200, WX_OK, 93, 102, 86, 2, false },
    { "forecast-cold.http", 200, WX_OK, -425, -405, -439, 3, true },
    { "forecast-error.http", 400, WX_BAD, WX_NONE, WX_NONE, WX_NONE, -1, true },
  };

  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    size_t   n = 0;
    char    *t = load(cases[i].file, &n), *body;
    int      status = 0;
    wx_now_t now;

    if (t == NULL)
      continue;
    body = wx_http_body(t, n, &status);
    CHECK(body != NULL && status == cases[i].status);
    CHECK(wx_forecast_read(body, &now) == cases[i].result);
    CHECK(now.temp10 == cases[i].temp10 && now.high10 == cases[i].high10 && now.low10 == cases[i].low10);
    CHECK(now.code == cases[i].code && now.day == cases[i].day);
    if (strstr(cases[i].file, "chunked") != NULL)
      CHECK(body[0] == '{' && body[strlen(body) - 1] == '}' && strchr(body, '\r') == NULL);
    free(t);
  }
  {
    char     reply[] = "garbage";
    int      status = 0;
    wx_now_t now;

    CHECK(wx_http_body(reply, sizeof reply - 1, &status) == NULL);
    CHECK(wx_forecast_read("{\"current_units\":{\"temperature_2m\":\"\xC2\xB0" "C\"}}", &now) == WX_BAD);
  }
  CHECK(wx_degrees(93, false) == 9 && wx_degrees(95, false) == 10 && wx_degrees(-425, false) == -43);
  CHECK(wx_degrees(-424, false) == -42 && wx_degrees(-4, false) == 0);
  CHECK(wx_degrees(93, true) == 49 && wx_degrees(-425, true) == -45 && wx_degrees(0, true) == 32);
  CHECK(wx_icon_of(0, true) == WXI_SUN && wx_icon_of(0, false) == WXI_MOON && wx_icon_of(2, true) == WXI_PARTLY_DAY);
  CHECK(wx_icon_of(2, false) == WXI_PARTLY_NIGHT && wx_icon_of(3, true) == WXI_CLOUD && wx_icon_of(45, true) == WXI_FOG);
  CHECK(wx_icon_of(53, true) == WXI_DRIZZLE && wx_icon_of(63, true) == WXI_RAIN && wx_icon_of(81, true) == WXI_RAIN);
  CHECK(wx_icon_of(73, true) == WXI_SNOW && wx_icon_of(86, true) == WXI_SNOW && wx_icon_of(99, true) == WXI_THUNDER);
  CHECK(wx_icon_of(-1, true) == WXI_NONE);
  for (int code = 0; code < 100; code++)
    CHECK(strlen(wx_words(code)) <= 18);
  CHECK(strcmp(wx_words(2), "Partly cloudy") == 0 && strcmp(wx_words(61), "Light rain") == 0);
}

static void remembered(void)
{
  static char file[4096], again[4096];
  wx_place_t  p, q;

  memset(&p, 0, sizeof p);
  snprintf(p.name, sizeof p.name, "Bristol");
  snprintf(p.region, sizeof p.region, "England");
  snprintf(p.country, sizeof p.country, "United Kingdom");
  p.lat = 51.45523;
  p.lon = -2.59665;
  wx_cache_file(NULL, " Bristol ", &p, file, sizeof file);
  CHECK(strstr(file, "\nBristol\t51.4552\t-2.5966\tBristol\tEngland\tUnited Kingdom\n") != NULL ||
        strstr(file, "\nBristol\t51.4552\t-2.5967\tBristol\tEngland\tUnited Kingdom\n") != NULL);
  CHECK(wx_cache_find(file, "bristol", &q) && strcmp(q.name, "Bristol") == 0 && strcmp(q.region, "England") == 0 &&
        strcmp(q.country, "United Kingdom") == 0 && near(q.lat, 51.4552) && q.lon < -2.5965 && q.lon > -2.5968);
  CHECK(!wx_cache_find(file, "Leeds", &q));
  CHECK(!wx_cache_find(file, "", &q));
  CHECK(!wx_cache_find(NULL, "Bristol", &q));
  snprintf(p.name, sizeof p.name, "Leeds");
  p.lat = 53.79648;
  p.lon = -1.54785;
  wx_cache_file(file, "Leeds, UK", &p, again, sizeof again);
  CHECK(strstr(again, "\nLeeds, UK\t53.7965") != NULL && strstr(again, "\nBristol\t") != NULL &&
        strstr(again, "\nLeeds, UK") < strstr(again, "\nBristol\t"));
  CHECK(wx_cache_find(again, "leeds, uk", &q) && strcmp(q.name, "Leeds") == 0);
  /* Typed again: one line for it, first. */
  snprintf(p.name, sizeof p.name, "Bristol");
  p.lat = 51.45523;
  p.lon = -2.59665;
  wx_cache_file(again, "BRISTOL", &p, file, sizeof file);
  CHECK(strstr(file, "\nBRISTOL\t") != NULL && strstr(file, "\nBristol\t") == NULL && strstr(file, "\nLeeds, UK\t") != NULL);
  /* No more than WX_REMEMBERED. */
  for (int i = 0; i < 12; i++) {
    char name[16];

    snprintf(name, sizeof name, "Town%d", i);
    snprintf(p.name, sizeof p.name, "%s", name);
    wx_cache_file(file, name, &p, again, sizeof again);
    memcpy(file, again, sizeof file);
  }
  {
    int lines = 0;

    for (const char *c = file; *c != 0; c++)
      lines += *c == '\n';
    CHECK(lines == 2 + WX_REMEMBERED);
    CHECK(wx_cache_find(file, "Town11", &q) && !wx_cache_find(file, "Town3", &q) && !wx_cache_find(file, "Leeds, UK", &q));
  }
}

/* --- the card ------------------------------------------------------------------- */

static void card_words(void)
{
  wx_card_t  c;
  wx_texts_t t;

  memset(&c, 0, sizeof c);
  c.state = WXS_NO_PLACE;
  wx_texts(&c, &t);
  CHECK(strcmp(t.title, "Weather") == 0 && strcmp(t.line1, "Choose a place\x8C") == 0 && t.icon == WXI_PARTLY_DAY);
  c.state = WXS_ASKING;
  snprintf(c.place, sizeof c.place, "Bristol");
  wx_texts(&c, &t);
  CHECK(strcmp(t.line1, "Getting the weather for") == 0 && strcmp(t.line2, "Bristol\x8C") == 0 && t.join);
  c.state = WXS_FAILED;
  c.reason = WXR_NO_NETWORK;
  wx_texts(&c, &t);
  CHECK(strcmp(t.title, "Bristol") == 0 && strcmp(t.line1, "No network") == 0 && strcmp(t.line2, "Click to try again") == 0 &&
        t.icon == WXI_OFFLINE);
  c.reason = WXR_NO_ANSWER;
  wx_texts(&c, &t);
  CHECK(strcmp(t.line1, "No answer from the weather service") == 0 && strcmp(t.line2, "Click to try again") == 0);
  c.reason = WXR_NOT_FOUND;
  snprintf(c.place, sizeof c.place, "Bristl");
  wx_texts(&c, &t);
  CHECK(strcmp(t.line1, "Place not found") == 0 && strcmp(t.line2, "Click to choose another place") == 0);
  c.state = WXS_ANSWERED;
  c.reason = WXR_NONE;
  snprintf(c.place, sizeof c.place, "Bristol");
  c.now.temp10 = 93;
  c.now.high10 = 102;
  c.now.low10 = 86;
  c.now.code = 2;
  c.now.day = true;
  c.hour = 1;
  c.minute = 16;
  wx_texts(&c, &t);
  CHECK(strcmp(t.title, "Bristol") == 0 && strcmp(t.big, "9\xB0") == 0 && strcmp(t.line1, "Partly cloudy") == 0);
  CHECK(strcmp(t.line2, "High 10\xB0  Low 9\xB0") == 0 && strcmp(t.foot, "Updated 01:16 \xB7 Open-Meteo") == 0);
  CHECK(t.icon == WXI_PARTLY_DAY);
  c.fahrenheit = true;
  wx_texts(&c, &t);
  CHECK(strcmp(t.big, "49\xB0") == 0 && strcmp(t.line2, "High 50\xB0  Low 47\xB0") == 0);
  c.fahrenheit = false;
  c.refreshing = true;
  wx_texts(&c, &t);
  CHECK(strcmp(t.foot, "Updating\x8C") == 0 && strcmp(t.big, "9\xB0") == 0);
  c.refreshing = false;
  c.reason = WXR_NO_NETWORK;
  wx_texts(&c, &t);
  CHECK(strcmp(t.foot, "Updated 01:16 \xB7 No network now") == 0);
  c.now.high10 = WX_NONE;
  wx_texts(&c, &t);
  CHECK(t.line2[0] == 0);
  snprintf(c.place, sizeof c.place, "Llanfairpwllgwyngyllgogerychwyrndrobwll");
  wx_texts(&c, &t);
  CHECK(strlen(t.title) == 26 && (unsigned char)t.title[25] == 0x8C);
}

/* The recorder: what wx_draw draws, written as a list for cardrender and
 * checked to be inside the card. */
static FILE   *shot;
static int32_t box[4];
static bool    outside, modern_now;
static int     ntexts, nimages;
static char    drawn[16][100];

static int32_t width(const char *s, int size16)
{
  /* Near enough: the desktop's font about 14 OS units a character (Noto
   * Sans at 14 pixels, which cardrender draws with, measures 13 to 15;
   * the board's desktop font "Saturday 5 December" 280), the big one 0.55
   * of its size (2.5 OS units a point). */
  return (int32_t)strlen(s) * (size16 == 0 ? 14 : size16 * 55 / 16 * 25 / 1000);
}

static void rgb_out(uint32_t c)
{
  fprintf(shot, " %02X%02X%02X", (unsigned)(c >> 8) & 255, (unsigned)(c >> 16) & 255, (unsigned)(c >> 24) & 255);
}

static void rec_card(const int32_t b[4], const char *title)
{
  fprintf(shot, "card %d %d %d %d %s\n", (int)b[0], (int)b[1], (int)b[2], (int)b[3], title);
}

static void rec_text(const char *s, int32_t x, int32_t y, uint32_t rgb, int size16)
{
  /* As c.widgets' text(): Modern's font; Classic's own size the Wimp's
   * system text, 8 OS units up; a size the outline font. */
  char kind = modern_now ? 'm' : size16 > 0 ? 'o' : 's';

  if (kind == 's')
    y += 8;
  fprintf(shot, "text %c %d %d %d", kind, size16, (int)x, (int)y);
  rgb_out(rgb);
  fprintf(shot, " %s\n", s);
  if (x < box[0] + 16 || x + width(s, size16) > box[2] - 8 || y < box[1] + 8 || y > box[3] - 40)
    outside = true;
  if (ntexts < 16)
    snprintf(drawn[ntexts++], sizeof drawn[0], "%s", s);
}

static void rec_image(int32_t x0, int32_t y0, int32_t w, int32_t h, const uint8_t *rgba)
{
  fprintf(shot, "image %d %d %d %d ", (int)x0, (int)y0, (int)w, (int)h);
  for (int32_t i = 0; i < w * h * 4; i++)
    fprintf(shot, "%02x", rgba[i]);
  fputc('\n', shot);
  if (x0 < box[0] || y0 < box[1] || x0 + w * 2 > box[2] || y0 + h * 2 > box[3] - 44)
    outside = true;
  nimages++;
}

static bool showed(const char *s)
{
  for (int i = 0; i < ntexts; i++)
    if (strcmp(drawn[i], s) == 0)
      return true;
  return false;
}

static const char *const style_names[3] = { "light", "dark", "classic" };

static void draw_one(const char *name, const wx_card_t *c, int style)
{
  char       path[200];
  wx_paint_t p;

  memset(&p, 0, sizeof p);
  p.modern = style < 2;
  p.dark = style == 1;
  p.xeig = p.yeig = 1;
  p.ink = !p.modern ? 0x00000000u : p.dark ? 0xF5F2F200u : 0x211D1D00u;
  p.ink2 = !p.modern ? 0x44444400u : p.dark ? 0xAEA6A600u : 0x766E6E00u;
  p.accent = p.dark ? 0xEA9E6E00u : 0xDB6F2A00u;
  p.card = rec_card;
  p.text = rec_text;
  p.width = width;
  p.image = rec_image;
  modern_now = p.modern;
  box[0] = 48;
  box[1] = 48;
  box[2] = 48 + WX_CARD_W;
  box[3] = 48 + WX_CARD_H;
  snprintf(path, sizeof path, "work/shots/weather-%s-%s.txt", name, style_names[style]);
  if ((shot = fopen(path, "w")) == NULL) {
    printf("FAIL can't write %s\n", path);
    failed++;
    return;
  }
  fprintf(shot, "canvas %d %d %s\n", WX_CARD_W + 96, WX_CARD_H + 96, style_names[style]);
  outside = false;
  ntexts = nimages = 0;
  wx_draw(c, box, &p);
  fclose(shot);
  if (outside)
    printf("FAIL %s-%s: drawn outside the card\n", name, style_names[style]);
  CHECK(!outside);
}

static void card_shots(void)
{
  wx_card_t c;

  for (int style = 0; style < 3; style++) {
    memset(&c, 0, sizeof c);
    c.state = WXS_NO_PLACE;
    draw_one("1-no-place", &c, style);
    CHECK(showed("Choose a place\x8C") && nimages == 1);
    c.state = WXS_ASKING;
    snprintf(c.place, sizeof c.place, "Bristol");
    draw_one("2-asking", &c, style);
    CHECK(showed("Getting the weather for Bristol\x8C"));
    snprintf(c.place, sizeof c.place, "Newport, Wales");
    draw_one("2-asking-long", &c, style);
    CHECK(showed("Getting the weather for") && showed("Newport, Wales\x8C"));
    c.state = WXS_FAILED;
    c.reason = WXR_NO_NETWORK;
    snprintf(c.place, sizeof c.place, "Bristol");
    draw_one("3-failed-network", &c, style);
    CHECK(showed("No network") && showed("Click to try again"));
    c.reason = WXR_NOT_FOUND;
    snprintf(c.place, sizeof c.place, "Bristl");
    draw_one("3-failed-not-found", &c, style);
    c.reason = WXR_NO_ANSWER;
    snprintf(c.place, sizeof c.place, "Bristol");
    draw_one("3-failed-no-answer", &c, style);
    CHECK(showed("No answer from the weather service"));
    c.state = WXS_ANSWERED;
    c.reason = WXR_NONE;
    c.now.temp10 = 93;
    c.now.high10 = 102;
    c.now.low10 = 86;
    c.now.code = 2;
    c.now.day = true;
    c.hour = 9;
    c.minute = 30;
    draw_one("4-answered", &c, style);
    CHECK(showed("9\xB0") && showed("Partly cloudy") && showed("High 10\xB0  Low 9\xB0") &&
          showed("Updated 09:30 \xB7 Open-Meteo") && nimages == 1);
    c.now.code = 0;
    c.now.day = false;
    c.now.temp10 = -425;
    c.now.high10 = -405;
    c.now.low10 = -439;
    c.reason = WXR_NO_NETWORK;
    draw_one("4-answered-cold-night-stale", &c, style);
    CHECK(showed("-43\xB0") && showed("Clear") && showed("Updated 09:30 \xB7 No network now"));
    c.reason = WXR_NONE;
    c.now.code = 63;
    c.now.day = true;
    c.now.temp10 = 121;
    c.now.high10 = 140;
    c.now.low10 = 77;
    c.fahrenheit = true;
    draw_one("4-answered-rain-fahrenheit", &c, style);
    CHECK(showed("54\xB0") && showed("Rain") && showed("High 57\xB0  Low 46\xB0"));
  }
}

static void icons(void)
{
  static uint8_t px[48 * 48 * 4];

  for (int style = 0; style < 3; style++)
    for (int icon = 0; icon < WXI_COUNT; icon++) {
      int opaque = 0, soft = 0;

      wx_icon_pixels(icon, 48, 48, style, px);
      for (int i = 0; i < 48 * 48; i++) {
        opaque += px[i * 4 + 3] == 255;
        soft += px[i * 4 + 3] > 0 && px[i * 4 + 3] < 255;
      }
      /* Something there, its edges smoothed, its corners clear. */
      CHECK(opaque > 60 && soft > 20);
      CHECK(px[3] == 0 && px[(48 * 48 - 1) * 4 + 3] == 0);
    }
  /* The sheet of them all, to be looked at. */
  for (int style = 0; style < 3; style++) {
    char  path[200];
    FILE *f;

    snprintf(path, sizeof path, "work/shots/weather-icons-%s.txt", style_names[style]);
    if ((f = fopen(path, "w")) == NULL)
      continue;
    fprintf(f, "canvas %d %d %s\n", WXI_COUNT * 112 + 32, 160, style_names[style]);
    fprintf(f, "card 16 16 %d 144 Icons\n", WXI_COUNT * 112 + 16);
    for (int icon = 0; icon < WXI_COUNT; icon++) {
      wx_icon_pixels(icon, 48, 48, style, px);
      fprintf(f, "image %d 24 48 48 ", 32 + icon * 112);
      for (int i = 0; i < 48 * 48 * 4; i++)
        fprintf(f, "%02x", px[i]);
      fputc('\n', f);
    }
    fclose(f);
  }
}

int main(void)
{
  typed();
  requests();
  geocoding();
  forecasts();
  remembered();
  card_words();
  card_shots();
  icons();
  printf("weathertest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
