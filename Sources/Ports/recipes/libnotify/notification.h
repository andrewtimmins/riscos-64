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
/* notification.h: libnotify 0.8's NotifyNotification (Recipe), RiscOS-64's
 * own code: the same names, types and signals. */

#ifndef LIBNOTIFY_NOTIFICATION_H
#define LIBNOTIFY_NOTIFICATION_H

#include <glib.h>
#include <glib-object.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

G_BEGIN_DECLS

#define NOTIFY_EXPIRES_DEFAULT -1
#define NOTIFY_EXPIRES_NEVER   0

#define NOTIFY_TYPE_NOTIFICATION (notify_notification_get_type())
G_DECLARE_FINAL_TYPE(NotifyNotification, notify_notification, NOTIFY, NOTIFICATION, GObject)
#define NOTIFY_NOTIFICATION_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), NOTIFY_TYPE_NOTIFICATION, NotifyNotificationClass))

typedef enum {
  NOTIFY_URGENCY_LOW,
  NOTIFY_URGENCY_NORMAL,
  NOTIFY_URGENCY_CRITICAL
} NotifyUrgency;

typedef enum {
  NOTIFY_CLOSED_REASON_UNSET = -1,
  NOTIFY_CLOSED_REASON_EXPIRED = 1,
  NOTIFY_CLOSED_REASON_DISMISSED = 2,
  NOTIFY_CLOSED_REASON_API_REQUEST = 3,
  NOTIFY_CLOSED_REASON_UNDEFIEND = 4
} NotifyClosedReason;

typedef void (*NotifyActionCallback)(NotifyNotification *notification, char *action, gpointer user_data);
#define NOTIFY_ACTION_CALLBACK(func) ((NotifyActionCallback)(func))

NotifyNotification *notify_notification_new(const char *summary, const char *body, const char *icon);
gboolean notify_notification_update(NotifyNotification *notification, const char *summary, const char *body,
                                    const char *icon);
gboolean notify_notification_show(NotifyNotification *notification, GError **error);
void     notify_notification_set_timeout(NotifyNotification *notification, gint timeout);
void     notify_notification_set_category(NotifyNotification *notification, const char *category);
void     notify_notification_set_urgency(NotifyNotification *notification, NotifyUrgency urgency);
void     notify_notification_set_image_from_pixbuf(NotifyNotification *notification, GdkPixbuf *pixbuf);
void     notify_notification_set_icon_from_pixbuf(NotifyNotification *notification, GdkPixbuf *icon);
void     notify_notification_set_hint(NotifyNotification *notification, const char *key, GVariant *value);
void     notify_notification_set_hint_int32(NotifyNotification *notification, const char *key, gint value);
void     notify_notification_set_hint_uint32(NotifyNotification *notification, const char *key, guint value);
void     notify_notification_set_hint_double(NotifyNotification *notification, const char *key, gdouble value);
void     notify_notification_set_hint_string(NotifyNotification *notification, const char *key, const char *value);
void     notify_notification_set_hint_byte(NotifyNotification *notification, const char *key, guchar value);
void     notify_notification_set_hint_byte_array(NotifyNotification *notification, const char *key,
                                                 const guchar *value, gsize len);
void     notify_notification_set_app_name(NotifyNotification *notification, const char *app_name);
void     notify_notification_set_app_icon(NotifyNotification *notification, const char *app_icon);
void     notify_notification_clear_hints(NotifyNotification *notification);
void     notify_notification_add_action(NotifyNotification *notification, const char *action, const char *label,
                                        NotifyActionCallback callback, gpointer user_data,
                                        GFreeFunc free_func);
const char *notify_notification_get_activation_token(NotifyNotification *notification);
GAppLaunchContext *notify_notification_get_activation_app_launch_context(NotifyNotification *notification);
void     notify_notification_clear_actions(NotifyNotification *notification);
gboolean notify_notification_close(NotifyNotification *notification, GError **error);
gint     notify_notification_get_closed_reason(const NotifyNotification *notification);

G_END_DECLS

#endif
