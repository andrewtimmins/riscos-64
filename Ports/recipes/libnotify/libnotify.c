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

/* libnotify.c: libnotify 0.8's API (notify.h, notification.h) on the
 * Notify module (Desktop.Notify h.notify): notify_notification_show is
 * Notify_Send with the program's name, the summary, the body, the icon
 * (a sprite name, if the Wimp has one by that name), the timeout, the
 * urgency and up to three actions; close is Notify_Close.  While a shown
 * notification has actions, or anyone listens for "closed", a GLib
 * timeout asks Notify_State five times a second: a chosen action runs its
 * callback, and the end emits "closed".  Hints, categories and pictures
 * are taken and not used. */

#include <string.h>

#include <glib.h>
#include <glib-object.h>
#include <gio/gio.h>

#include "kernel.h"
#include "swis.h"

#include "libnotify/notify.h"

#define Notify_Send  0x82800
#define Notify_Close 0x82801
#define Notify_State 0x82809
#define NF_REPLACE   4L

static char    *app_name, *app_icon;
static gboolean initted;

gboolean notify_init(const char *name)
{
  if (initted)
    return TRUE;
  if (name == NULL)
    name = g_get_application_name() != NULL ? g_get_application_name() : g_get_prgname();
  notify_set_app_name(name);
  initted = TRUE;
  return TRUE;
}

void notify_uninit(void)
{
  g_clear_pointer(&app_name, g_free);
  g_clear_pointer(&app_icon, g_free);
  initted = FALSE;
}

gboolean notify_is_initted(void) { return initted; }
const char *notify_get_app_name(void) { return app_name; }
const char *notify_get_app_icon(void) { return app_icon; }

void notify_set_app_name(const char *name)
{
  g_free(app_name);
  app_name = g_strdup(name != NULL ? name : "");
}

void notify_set_app_icon(const char *icon)
{
  g_free(app_icon);
  app_icon = g_strdup(icon);
}

GList *notify_get_server_caps(void)
{
  GList *caps = NULL;

  caps = g_list_append(caps, g_strdup("actions"));
  caps = g_list_append(caps, g_strdup("body"));
  caps = g_list_append(caps, g_strdup("icon-static"));
  caps = g_list_append(caps, g_strdup("persistence"));
  return caps;
}

gboolean notify_get_server_info(char **name, char **vendor, char **version, char **spec)
{
  if (name) *name = g_strdup("Notify");
  if (vendor) *vendor = g_strdup("RiscOS-64");
  if (version) *version = g_strdup("0.01");
  if (spec) *spec = g_strdup("1.2");
  return TRUE;
}

/* --- the notification ------------------------------------------------------------- */

typedef struct {
  char                *name, *label;
  NotifyActionCallback callback;
  gpointer             user_data;
  GFreeFunc            free_func;
} action_t;

struct _NotifyNotification {
  GObject  parent;
  guint32  id;
  char    *summary, *body, *icon, *app;
  gint     timeout;
  NotifyUrgency urgency;
  GList   *actions;                       /* action_t */
  guint    watch;
  gint     closed_reason;
};

G_DEFINE_TYPE(NotifyNotification, notify_notification, G_TYPE_OBJECT)

enum { SIGNAL_CLOSED, SIGNALS };
static guint signals[SIGNALS];

enum { PROP_0, PROP_ID, PROP_APP_NAME, PROP_SUMMARY, PROP_BODY, PROP_ICON_NAME, PROP_CLOSED_REASON, PROPS };
static GParamSpec *props[PROPS];

static void action_free(gpointer p)
{
  action_t *a = p;

  if (a->free_func != NULL)
    a->free_func(a->user_data);
  g_free(a->name);
  g_free(a->label);
  g_free(a);
}

static void stop_watch(NotifyNotification *n)
{
  if (n->watch != 0) {
    g_source_remove(n->watch);
    n->watch = 0;
  }
}

static void notify_notification_finalize(GObject *o)
{
  NotifyNotification *n = NOTIFY_NOTIFICATION(o);

  stop_watch(n);
  g_list_free_full(n->actions, action_free);
  g_free(n->summary);
  g_free(n->body);
  g_free(n->icon);
  g_free(n->app);
  G_OBJECT_CLASS(notify_notification_parent_class)->finalize(o);
}

static void get_property(GObject *o, guint id, GValue *v, GParamSpec *spec)
{
  NotifyNotification *n = NOTIFY_NOTIFICATION(o);

  switch (id) {
  case PROP_ID: g_value_set_int(v, (gint)n->id); break;
  case PROP_APP_NAME: g_value_set_string(v, n->app); break;
  case PROP_SUMMARY: g_value_set_string(v, n->summary); break;
  case PROP_BODY: g_value_set_string(v, n->body); break;
  case PROP_ICON_NAME: g_value_set_string(v, n->icon); break;
  case PROP_CLOSED_REASON: g_value_set_int(v, n->closed_reason); break;
  default: G_OBJECT_WARN_INVALID_PROPERTY_ID(o, id, spec); break;
  }
}

static void set_property(GObject *o, guint id, const GValue *v, GParamSpec *spec)
{
  NotifyNotification *n = NOTIFY_NOTIFICATION(o);

  switch (id) {
  case PROP_ID: n->id = (guint32)g_value_get_int(v); break;
  case PROP_APP_NAME: g_free(n->app); n->app = g_value_dup_string(v); break;
  case PROP_SUMMARY: g_free(n->summary); n->summary = g_value_dup_string(v); break;
  case PROP_BODY: g_free(n->body); n->body = g_value_dup_string(v); break;
  case PROP_ICON_NAME: g_free(n->icon); n->icon = g_value_dup_string(v); break;
  default: G_OBJECT_WARN_INVALID_PROPERTY_ID(o, id, spec); break;
  }
}

static void notify_notification_class_init(NotifyNotificationClass *k)
{
  GObjectClass *o = G_OBJECT_CLASS(k);

  o->finalize = notify_notification_finalize;
  o->get_property = get_property;
  o->set_property = set_property;
  signals[SIGNAL_CLOSED] = g_signal_new("closed", G_TYPE_FROM_CLASS(k), G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
                                        G_TYPE_NONE, 0);
  props[PROP_ID] = g_param_spec_int("id", "ID", "The notification's id", 0, G_MAXINT32, 0, G_PARAM_READWRITE);
  props[PROP_APP_NAME] = g_param_spec_string("app-name", "App name", "The program's name", NULL, G_PARAM_READWRITE);
  props[PROP_SUMMARY] = g_param_spec_string("summary", "Summary", "The summary", NULL, G_PARAM_READWRITE);
  props[PROP_BODY] = g_param_spec_string("body", "Body", "The body", NULL, G_PARAM_READWRITE);
  props[PROP_ICON_NAME] = g_param_spec_string("icon-name", "Icon", "The icon's name", NULL, G_PARAM_READWRITE);
  props[PROP_CLOSED_REASON] = g_param_spec_int("closed-reason", "Closed reason", "Why it closed", -1, G_MAXINT32, -1,
                                               G_PARAM_READABLE);
  g_object_class_install_properties(o, PROPS, props);
}

static void notify_notification_init(NotifyNotification *n)
{
  n->timeout = NOTIFY_EXPIRES_DEFAULT;
  n->urgency = NOTIFY_URGENCY_NORMAL;
  n->closed_reason = NOTIFY_CLOSED_REASON_UNSET;
}

NotifyNotification *notify_notification_new(const char *summary, const char *body, const char *icon)
{
  return g_object_new(NOTIFY_TYPE_NOTIFICATION, "summary", summary, "body", body, "icon-name", icon, NULL);
}

gboolean notify_notification_update(NotifyNotification *n, const char *summary, const char *body, const char *icon)
{
  g_return_val_if_fail(NOTIFY_IS_NOTIFICATION(n), FALSE);
  g_object_set(n, "summary", summary, "body", body, "icon-name", icon, NULL);
  return TRUE;
}

/* The state, asked five times a second while it matters. */
static gboolean watch(gpointer data)
{
  NotifyNotification *n = data;
  char                chosen[32] = "";
  long                state = 1;

  if (_swix(Notify_State, _INR(0, 2) | _OUT(0), (long)n->id, chosen, (long)sizeof chosen, &state) != NULL)
    state = 1;
  if (state == 0)
    return G_SOURCE_CONTINUE;
  n->watch = 0;
  if (state == 2) {
    for (GList *l = n->actions; l != NULL; l = l->next) {
      action_t *a = l->data;

      if (strcmp(a->name, chosen) == 0 && a->callback != NULL) {
        g_object_ref(n);
        a->callback(n, a->name, a->user_data);
        g_object_unref(n);
        break;
      }
    }
    n->closed_reason = NOTIFY_CLOSED_REASON_DISMISSED;
  } else
    n->closed_reason = NOTIFY_CLOSED_REASON_EXPIRED;
  g_signal_emit(n, signals[SIGNAL_CLOSED], 0);
  return G_SOURCE_REMOVE;
}

gboolean notify_notification_show(NotifyNotification *n, GError **error)
{
  GString         *actions = g_string_new(NULL);
  const char      *name = n->app != NULL ? n->app : app_name;
  long             id = 0, timeout;
  _kernel_oserror *e;

  g_return_val_if_fail(NOTIFY_IS_NOTIFICATION(n), FALSE);
  for (GList *l = n->actions; l != NULL; l = l->next) {
    action_t *a = l->data;

    g_string_append_len(actions, a->name, (gssize)strlen(a->name) + 1);
    g_string_append_len(actions, a->label, (gssize)strlen(a->label) + 1);
  }
  g_string_append_c(actions, 0);
  timeout = n->timeout < 0 ? -1L : (long)(n->timeout + 9) / 10;
  e = _swix(Notify_Send, _INR(0, 7) | _OUT(0), (long)n->urgency | (n->id != 0 ? NF_REPLACE : 0L),
            name != NULL ? name : "", n->summary != NULL ? n->summary : "", n->body != NULL ? n->body : "",
            n->icon, timeout, n->actions != NULL ? actions->str : NULL, (long)n->id, &id);
  g_string_free(actions, TRUE);
  if (e != NULL) {
    g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED, e->errmess);
    return FALSE;
  }
  n->id = (guint32)id;
  stop_watch(n);
  if (id != 0)
    n->watch = g_timeout_add(200, watch, n);
  return TRUE;
}

void notify_notification_set_timeout(NotifyNotification *n, gint timeout) { n->timeout = timeout; }
void notify_notification_set_urgency(NotifyNotification *n, NotifyUrgency urgency) { n->urgency = urgency; }
void notify_notification_set_category(NotifyNotification *n, const char *c) { (void)n; (void)c; }
void notify_notification_set_image_from_pixbuf(NotifyNotification *n, GdkPixbuf *p) { (void)n; (void)p; }
void notify_notification_set_icon_from_pixbuf(NotifyNotification *n, GdkPixbuf *p) { (void)n; (void)p; }
void notify_notification_set_hint(NotifyNotification *n, const char *k, GVariant *v)
{
  (void)n;
  (void)k;
  if (v != NULL && g_variant_is_floating(v))
    g_variant_unref(g_variant_ref_sink(v));
}
void notify_notification_set_hint_int32(NotifyNotification *n, const char *k, gint v) { (void)n; (void)k; (void)v; }
void notify_notification_set_hint_uint32(NotifyNotification *n, const char *k, guint v) { (void)n; (void)k; (void)v; }
void notify_notification_set_hint_double(NotifyNotification *n, const char *k, gdouble v) { (void)n; (void)k; (void)v; }
void notify_notification_set_hint_string(NotifyNotification *n, const char *k, const char *v) { (void)n; (void)k; (void)v; }
void notify_notification_set_hint_byte(NotifyNotification *n, const char *k, guchar v) { (void)n; (void)k; (void)v; }
void notify_notification_set_hint_byte_array(NotifyNotification *n, const char *k, const guchar *v, gsize l)
{
  (void)n; (void)k; (void)v; (void)l;
}
void notify_notification_clear_hints(NotifyNotification *n) { (void)n; }
void notify_notification_set_app_name(NotifyNotification *n, const char *name) { g_object_set(n, "app-name", name, NULL); }
void notify_notification_set_app_icon(NotifyNotification *n, const char *icon) { (void)n; (void)icon; }
const char *notify_notification_get_activation_token(NotifyNotification *n) { (void)n; return NULL; }
GAppLaunchContext *notify_notification_get_activation_app_launch_context(NotifyNotification *n) { (void)n; return NULL; }

void notify_notification_add_action(NotifyNotification *n, const char *action, const char *label,
                                    NotifyActionCallback callback, gpointer user_data, GFreeFunc free_func)
{
  action_t *a = g_new0(action_t, 1);

  a->name = g_strdup(action);
  a->label = g_strdup(label);
  a->callback = callback;
  a->user_data = user_data;
  a->free_func = free_func;
  n->actions = g_list_append(n->actions, a);
}

void notify_notification_clear_actions(NotifyNotification *n)
{
  g_list_free_full(n->actions, action_free);
  n->actions = NULL;
}

gboolean notify_notification_close(NotifyNotification *n, GError **error)
{
  _kernel_oserror *e;

  if (n->id == 0)
    return TRUE;
  e = _swix(Notify_Close, _IN(0), (long)n->id);
  if (e != NULL) {
    g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED, e->errmess);
    return FALSE;
  }
  return TRUE;
}

gint notify_notification_get_closed_reason(const NotifyNotification *n) { return n->closed_reason; }
