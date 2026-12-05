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
/* hosttls.h: c/hosttls.c, the host's stand-in for AcornSSL. */
#ifndef hosttls_h
#define hosttls_h
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct htls htls_t;

bool           htls_setup(const char *dir, const char *id);
const uint8_t *htls_my_key(size_t *len);
htls_t        *htls_start(int fd, bool server);     /* handshake made; NULL if it failed */
size_t         htls_peer_key(htls_t *t, uint8_t *out, size_t size);
size_t         htls_peer_cert(htls_t *t, uint8_t *out, size_t size);
const char    *htls_version(htls_t *t);
long           htls_read(htls_t *t, void *buf, size_t len);
bool           htls_pending(htls_t *t);
bool           htls_write(htls_t *t, const void *buf, size_t len);
void           htls_close(htls_t *t);
int            htls_fd(htls_t *t);
#endif
