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
/* notify.h: libnotify 0.8's interface (Recipe), RiscOS-64's own code. */

#ifndef LIBNOTIFY_NOTIFY_H
#define LIBNOTIFY_NOTIFY_H

#include <glib.h>
#include <libnotify/notify-features.h>
#include <libnotify/notification.h>

G_BEGIN_DECLS

gboolean    notify_init(const char *app_name);
void        notify_uninit(void);
gboolean    notify_is_initted(void);
const char *notify_get_app_name(void);
void        notify_set_app_name(const char *app_name);
const char *notify_get_app_icon(void);
void        notify_set_app_icon(const char *app_icon);
GList      *notify_get_server_caps(void);
gboolean    notify_get_server_info(char **ret_name, char **ret_vendor, char **ret_version,
                                   char **ret_spec_version);

G_END_DECLS

#endif
