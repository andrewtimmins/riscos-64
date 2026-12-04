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


/* keyringd: the freedesktop Secret Service (org.freedesktop.secrets) on
 * the person's session bus, over the Keyring module's SWIs (Doc.Plans.
 * Keyring 5), so libsecret's users (Chromium, GNOME programs, secret-tool)
 * keep their passwords in the person's login keyring unchanged.
 *
 * It is a translation, not a store: every call is a Keyring SWI on the
 * caller's own keyring (this program runs as the person, started by the
 * session bus).  The objects:
 *
 *   /org/freedesktop/secrets                          Service
 *   /org/freedesktop/secrets/session/<n>              Session ("plain")
 *   /org/freedesktop/secrets/collection/login         Collection
 *   /org/freedesktop/secrets/aliases/default          the same Collection
 *   /org/freedesktop/secrets/collection/login/<id>    Item (<id> the
 *                                                      Keyring item's id)
 *
 * Only "plain" sessions: the bus is the person's own socket, readable by
 * them alone.  OpenSession with another algorithm answers
 * org.freedesktop.DBus.Error.NotSupported, on which libsecret falls back
 * to plain.  No prompts: the login keyring is unlocked at log-in, so
 * Unlock unlocks nothing it is not already and returns prompt "/".
 *
 * On GLib's GDBus (static, from the glib port). */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <gio/gio.h>

#include "kernel.h"
#include "swis.h"

#define Keyring_Status 0x827C2
#define Keyring_Store  0x827C3
#define Keyring_Search 0x827C4
#define Keyring_Read   0x827C5
#define Keyring_Delete 0x827C6
#define Keyring_Modify 0x827C7

#define ROOT        "/org/freedesktop/secrets"
#define SESSIONS    ROOT "/session"
#define COLLECTION  ROOT "/collection/login"
#define ALIASES     ROOT "/aliases"
#define IFACE       "org.freedesktop.Secret."

static GDBusConnection *bus;
static GDBusNodeInfo   *xml;
static GHashTable      *sessions;    /* path -> owner's unique name */
static unsigned         next_session = 1;
static bool             verbose;

static const char introspection[] =
  "<node>"
  " <interface name='org.freedesktop.Secret.Service'>"
  "  <method name='OpenSession'><arg name='algorithm' type='s' direction='in'/>"
  "   <arg name='input' type='v' direction='in'/><arg name='output' type='v' direction='out'/>"
  "   <arg name='result' type='o' direction='out'/></method>"
  "  <method name='CreateCollection'><arg name='properties' type='a{sv}' direction='in'/>"
  "   <arg name='alias' type='s' direction='in'/><arg name='collection' type='o' direction='out'/>"
  "   <arg name='prompt' type='o' direction='out'/></method>"
  "  <method name='SearchItems'><arg name='attributes' type='a{ss}' direction='in'/>"
  "   <arg name='unlocked' type='ao' direction='out'/><arg name='locked' type='ao' direction='out'/></method>"
  "  <method name='Unlock'><arg name='objects' type='ao' direction='in'/>"
  "   <arg name='unlocked' type='ao' direction='out'/><arg name='prompt' type='o' direction='out'/></method>"
  "  <method name='Lock'><arg name='objects' type='ao' direction='in'/>"
  "   <arg name='locked' type='ao' direction='out'/><arg name='Prompt' type='o' direction='out'/></method>"
  "  <method name='GetSecrets'><arg name='items' type='ao' direction='in'/>"
  "   <arg name='session' type='o' direction='in'/>"
  "   <arg name='secrets' type='a{o(oayays)}' direction='out'/></method>"
  "  <method name='ReadAlias'><arg name='name' type='s' direction='in'/>"
  "   <arg name='collection' type='o' direction='out'/></method>"
  "  <method name='SetAlias'><arg name='name' type='s' direction='in'/>"
  "   <arg name='collection' type='o' direction='in'/></method>"
  "  <signal name='CollectionCreated'><arg name='collection' type='o'/></signal>"
  "  <signal name='CollectionDeleted'><arg name='collection' type='o'/></signal>"
  "  <signal name='CollectionChanged'><arg name='collection' type='o'/></signal>"
  "  <property name='Collections' type='ao' access='read'/>"
  " </interface>"
  " <interface name='org.freedesktop.Secret.Session'>"
  "  <method name='Close'/>"
  " </interface>"
  " <interface name='org.freedesktop.Secret.Collection'>"
  "  <method name='Delete'><arg name='prompt' type='o' direction='out'/></method>"
  "  <method name='SearchItems'><arg name='attributes' type='a{ss}' direction='in'/>"
  "   <arg name='results' type='ao' direction='out'/></method>"
  "  <method name='CreateItem'><arg name='properties' type='a{sv}' direction='in'/>"
  "   <arg name='secret' type='(oayays)' direction='in'/><arg name='replace' type='b' direction='in'/>"
  "   <arg name='item' type='o' direction='out'/><arg name='prompt' type='o' direction='out'/></method>"
  "  <signal name='ItemCreated'><arg name='item' type='o'/></signal>"
  "  <signal name='ItemDeleted'><arg name='item' type='o'/></signal>"
  "  <signal name='ItemChanged'><arg name='item' type='o'/></signal>"
  "  <property name='Items' type='ao' access='read'/>"
  "  <property name='Label' type='s' access='readwrite'/>"
  "  <property name='Locked' type='b' access='read'/>"
  "  <property name='Created' type='t' access='read'/>"
  "  <property name='Modified' type='t' access='read'/>"
  " </interface>"
  " <interface name='org.freedesktop.Secret.Item'>"
  "  <method name='Delete'><arg name='Prompt' type='o' direction='out'/></method>"
  "  <method name='GetSecret'><arg name='session' type='o' direction='in'/>"
  "   <arg name='secret' type='(oayays)' direction='out'/></method>"
  "  <method name='SetSecret'><arg name='secret' type='(oayays)' direction='in'/></method>"
  "  <property name='Locked' type='b' access='read'/>"
  "  <property name='Attributes' type='a{ss}' access='readwrite'/>"
  "  <property name='Label' type='s' access='readwrite'/>"
  "  <property name='Created' type='t' access='read'/>"
  "  <property name='Modified' type='t' access='read'/>"
  " </interface>"
  "</node>";

static GDBusInterfaceInfo *iface(const char *name)
{
  return g_dbus_node_info_lookup_interface(xml, name);
}

static void say(const char *format, ...)
{
  va_list ap;

  if (!verbose)
    return;
  va_start(ap, format);
  fputs("keyringd: ", stderr);
  vfprintf(stderr, format, ap);
  fputc('\n', stderr);
  va_end(ap);
}

/* --- the Keyring SWIs ----------------------------------------------------- */

static bool unlocked(void)
{
  long flags = 0, items = 0;

  return _swix(Keyring_Status, _INR(0, 1) | _OUTR(0, 1), 0L, 0L, &flags, &items) == NULL &&
         (flags & 2) != 0;
}

/* One field of an item, malloc'd with a terminator after it; NULL if
 * there is no such item. */
static char *kr_read(uint32_t id, int what, size_t *length)
{
  long  size = 0;
  char *buf;

  if (_swix(Keyring_Read, _INR(0, 3) | _OUT(3), (long)what, (long)id, 0L, 0L, &size) != NULL)
    return NULL;
  if ((buf = malloc((size_t)size + 1)) == NULL)
    return NULL;
  if (_swix(Keyring_Read, _INR(0, 3) | _OUT(3), (long)what, (long)id, buf, size, &size) != NULL) {
    free(buf);
    return NULL;
  }
  buf[size] = '\0';
  if (length != NULL)
    *length = (size_t)size;
  return buf;
}

static bool exists(uint32_t id)
{
  long size = 0;

  return _swix(Keyring_Read, _INR(0, 3) | _OUT(3), 0L, (long)id, 0L, 0L, &size) == NULL;
}

/* a{ss} as the SWIs' "name\0value\0...\0", malloc'd. */
static char *pairs(GVariant *dict, size_t *length)
{
  GVariantIter it;
  const char  *k, *v;
  GString     *s = g_string_new(NULL);

  g_variant_iter_init(&it, dict);
  while (g_variant_iter_next(&it, "{&s&s}", &k, &v)) {
    g_string_append_len(s, k, (gssize)strlen(k) + 1);
    g_string_append_len(s, v, (gssize)strlen(v) + 1);
  }
  g_string_append_c(s, '\0');
  if (length != NULL)
    *length = s->len;
  return g_string_free(s, FALSE);
}

static GVariant *attributes_of(uint32_t id)
{
  GVariantBuilder b;
  size_t          n = 0;
  char           *a = kr_read(id, 1, &n);

  g_variant_builder_init(&b, G_VARIANT_TYPE("a{ss}"));
  for (size_t at = 0; a != NULL && at < n && a[at] != '\0';) {
    const char *name = a + at, *value = name + strlen(name) + 1;

    g_variant_builder_add(&b, "{ss}", name, value);
    at = (size_t)(value - a) + strlen(value) + 1;
  }
  free(a);
  return g_variant_builder_end(&b);
}

static char *item_path(uint32_t id)
{
  return g_strdup_printf(COLLECTION "/%u", (unsigned)id);
}

/* The item's id from its path (collection or alias form), else 0. */
static uint32_t item_id(const char *path)
{
  const char *p = NULL;
  char       *end;
  unsigned long n;

  if (g_str_has_prefix(path, COLLECTION "/"))
    p = path + strlen(COLLECTION "/");
  else if (g_str_has_prefix(path, ALIASES "/default/"))
    p = path + strlen(ALIASES "/default/");
  if (p == NULL || *p == '\0')
    return 0;
  n = strtoul(p, &end, 10);
  return *end == '\0' ? (uint32_t)n : 0;
}

/* The matching items' paths, as ao. */
static GVariant *search(GVariant *dict)
{
  GVariantBuilder b;
  char           *match = pairs(dict, NULL);
  long            id = 0;

  g_variant_builder_init(&b, G_VARIANT_TYPE("ao"));
  while (_swix(Keyring_Search, _INR(0, 2) | _OUT(0), 0L, match, id, &id) == NULL && id != 0) {
    char *p = item_path((uint32_t)id);

    g_variant_builder_add(&b, "o", p);
    g_free(p);
  }
  g_free(match);
  return g_variant_builder_end(&b);
}

static GVariant *all_items(void)
{
  GVariant *empty = g_variant_new_array(G_VARIANT_TYPE("{ss}"), NULL, 0);
  GVariant *r;

  g_variant_ref_sink(empty);
  r = search(empty);
  g_variant_unref(empty);
  return r;
}

/* (oayays) of an item for a session, or NULL. */
static GVariant *secret_of(uint32_t id, const char *session)
{
  size_t    n = 0;
  char     *s = kr_read(id, 2, &n), *type = kr_read(id, 3, NULL);
  GVariant *v;

  if (s == NULL) {
    free(type);
    return NULL;
  }
  v = g_variant_new("(o@ay@ays)", session,
                    g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, "", 0, 1),
                    g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, s, n, 1),
                    type != NULL && *type != '\0' ? type : "text/plain");
  memset(s, 0, n);
  free(s);
  free(type);
  return v;
}

static bool session_ok(const char *path, const char *sender)
{
  const char *owner = g_hash_table_lookup(sessions, path);

  return owner != NULL && g_strcmp0(owner, sender) == 0;
}

static void error(GDBusMethodInvocation *inv, const char *name, const char *text)
{
  say("%s: %s", name, text);
  g_dbus_method_invocation_return_dbus_error(inv, name, text);
}

static void kr_error(GDBusMethodInvocation *inv, const _kernel_oserror *e)
{
  error(inv, (e->errnum & 0xFF) == 0 ? "org.freedesktop.Secret.Error.IsLocked"
             : (e->errnum & 0xFF) == 2 ? "org.freedesktop.Secret.Error.NoSuchObject"
                                       : "org.freedesktop.DBus.Error.Failed",
        e->errmess);
}

static void emit(const char *signal, uint32_t id)
{
  char *p = item_path(id);

  g_dbus_connection_emit_signal(bus, NULL, COLLECTION, IFACE "Collection", signal,
                                g_variant_new("(o)", p), NULL);
  g_free(p);
}

/* --- Service ------------------------------------------------------------- */

static void service_call(GDBusConnection *c, const char *sender, const char *path,
                         const char *interface, const char *method, GVariant *args,
                         GDBusMethodInvocation *inv, gpointer data)
{
  (void)c; (void)path; (void)interface; (void)data;
  say("Service.%s from %s", method, sender);

  if (strcmp(method, "OpenSession") == 0) {
    const char *algorithm;
    GVariant   *input;
    char       *p;

    g_variant_get(args, "(&sv)", &algorithm, &input);
    g_variant_unref(input);
    if (strcmp(algorithm, "plain") != 0) {
      error(inv, "org.freedesktop.DBus.Error.NotSupported", "only plain sessions are offered");
      return;
    }
    p = g_strdup_printf(SESSIONS "/%u", next_session++);
    g_hash_table_insert(sessions, g_strdup(p), g_strdup(sender));
    g_dbus_method_invocation_return_value(inv, g_variant_new("(vo)", g_variant_new_string(""), p));
    g_free(p);
  } else if (strcmp(method, "CreateCollection") == 0) {
    /* One keyring a person: every collection asked for is the login one. */
    g_dbus_method_invocation_return_value(inv, g_variant_new("(oo)", COLLECTION, "/"));
  } else if (strcmp(method, "SearchItems") == 0) {
    GVariant *dict = g_variant_get_child_value(args, 0), *found = search(dict);

    g_variant_unref(dict);
    if (unlocked())
      g_dbus_method_invocation_return_value(inv, g_variant_new("(@ao@ao)", found,
                                            g_variant_new_array(G_VARIANT_TYPE_OBJECT_PATH, NULL, 0)));
    else
      g_dbus_method_invocation_return_value(inv, g_variant_new("(@ao@ao)",
                                            g_variant_new_array(G_VARIANT_TYPE_OBJECT_PATH, NULL, 0), found));
  } else if (strcmp(method, "Unlock") == 0 || strcmp(method, "Lock") == 0) {
    /* Unlock: what is already unlocked is returned, with no prompt (the
     * keyring is unlocked at log-in, or from the Users page).  Lock: the
     * keyring is the person's session's; nothing is locked from here. */
    GVariant *objs = g_variant_get_child_value(args, 0);

    if (method[0] == 'U' && unlocked())
      g_dbus_method_invocation_return_value(inv, g_variant_new("(@ao" "o)", objs, "/"));
    else {
      g_variant_unref(objs);
      g_dbus_method_invocation_return_value(inv, g_variant_new("(@ao" "o)",
                                            g_variant_new_array(G_VARIANT_TYPE_OBJECT_PATH, NULL, 0), "/"));
    }
  } else if (strcmp(method, "GetSecrets") == 0) {
    GVariant       *items;
    const char     *session, *item;
    GVariantIter    it;
    GVariantBuilder b;

    g_variant_get(args, "(@ao&o)", &items, &session);
    if (!session_ok(session, sender)) {
      g_variant_unref(items);
      error(inv, "org.freedesktop.Secret.Error.NoSession", "no such session");
      return;
    }
    g_variant_builder_init(&b, G_VARIANT_TYPE("a{o(oayays)}"));
    g_variant_iter_init(&it, items);
    while (g_variant_iter_next(&it, "&o", &item)) {
      GVariant *s = secret_of(item_id(item), session);

      if (s != NULL)
        g_variant_builder_add(&b, "{o@(oayays)}", item, s);
    }
    g_variant_unref(items);
    g_dbus_method_invocation_return_value(inv, g_variant_new("(@a{o(oayays)})", g_variant_builder_end(&b)));
  } else if (strcmp(method, "ReadAlias") == 0) {
    const char *name;

    g_variant_get(args, "(&s)", &name);
    g_dbus_method_invocation_return_value(inv, g_variant_new("(o)",
                                          strcmp(name, "default") == 0 || strcmp(name, "login") == 0
                                          ? COLLECTION : "/"));
  } else if (strcmp(method, "SetAlias") == 0) {
    const char *name, *collection;

    g_variant_get(args, "(&s&o)", &name, &collection);
    if (strcmp(collection, COLLECTION) == 0)
      g_dbus_method_invocation_return_value(inv, NULL);
    else
      error(inv, "org.freedesktop.DBus.Error.NotSupported", "there is one collection, login");
  } else
    error(inv, "org.freedesktop.DBus.Error.UnknownMethod", method);
}

static GVariant *service_get(GDBusConnection *c, const char *sender, const char *path,
                             const char *interface, const char *property, GError **e, gpointer data)
{
  (void)c; (void)sender; (void)path; (void)interface; (void)data;
  if (strcmp(property, "Collections") == 0) {
    const char *one[] = { COLLECTION };

    return g_variant_new_objv(one, 1);
  }
  g_set_error(e, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY, "%s", property);
  return NULL;
}

static const GDBusInterfaceVTable service_vtable = { service_call, service_get, NULL, { 0 } };

/* --- Sessions ------------------------------------------------------------ */

static void session_call(GDBusConnection *c, const char *sender, const char *path,
                         const char *interface, const char *method, GVariant *args,
                         GDBusMethodInvocation *inv, gpointer data)
{
  (void)c; (void)interface; (void)args; (void)data;
  if (strcmp(method, "Close") == 0 && session_ok(path, sender)) {
    g_hash_table_remove(sessions, path);
    g_dbus_method_invocation_return_value(inv, NULL);
  } else
    error(inv, "org.freedesktop.Secret.Error.NoSession", "no such session");
}

static const GDBusInterfaceVTable session_vtable = { session_call, NULL, NULL, { 0 } };

static gchar **session_enumerate(GDBusConnection *c, const char *sender, const char *path, gpointer data)
{
  GPtrArray     *a = g_ptr_array_new();
  GHashTableIter it;
  gpointer       k, v;

  (void)c; (void)path; (void)data;
  g_hash_table_iter_init(&it, sessions);
  while (g_hash_table_iter_next(&it, &k, &v))
    if (g_strcmp0(v, sender) == 0)
      g_ptr_array_add(a, g_strdup(strrchr(k, '/') + 1));
  g_ptr_array_add(a, NULL);
  return (gchar **)g_ptr_array_free(a, FALSE);
}

static GDBusInterfaceInfo **session_introspect(GDBusConnection *c, const char *sender, const char *path,
                                               const char *node, gpointer data)
{
  GPtrArray *a = g_ptr_array_new();

  (void)c; (void)sender; (void)path; (void)data;
  if (node != NULL)
    g_ptr_array_add(a, g_dbus_interface_info_ref(iface(IFACE "Session")));
  g_ptr_array_add(a, NULL);
  return (GDBusInterfaceInfo **)g_ptr_array_free(a, FALSE);
}

static const GDBusInterfaceVTable *session_dispatch(GDBusConnection *c, const char *sender, const char *path,
                                                    const char *interface, const char *node,
                                                    gpointer *out, gpointer data)
{
  (void)c; (void)sender; (void)path; (void)interface; (void)data;
  *out = NULL;
  return node != NULL ? &session_vtable : NULL;
}

static const GDBusSubtreeVTable sessions_vtable = { session_enumerate, session_introspect, session_dispatch, { 0 } };

/* --- the Collection and its Items ---------------------------------------- */

static void create_item(const char *sender, GVariant *args, GDBusMethodInvocation *inv)
{
  GVariant              *props, *secret, *v;
  gboolean               replace;
  const char            *label = "", *session, *type;
  char                  *attrs = NULL, *p;
  gconstpointer          bytes;
  gsize                  n;
  GVariant              *value, *params;
  long                   id = 0;
  const _kernel_oserror *e;

  g_variant_get(args, "(@a{sv}@(oayays)b)", &props, &secret, &replace);
  if ((v = g_variant_lookup_value(props, IFACE "Item.Label", G_VARIANT_TYPE_STRING)) != NULL) {
    label = g_variant_get_string(v, NULL);
    g_variant_unref(v);         /* props keeps it alive */
  }
  if ((v = g_variant_lookup_value(props, IFACE "Item.Attributes", G_VARIANT_TYPE("a{ss}"))) != NULL) {
    attrs = pairs(v, NULL);
    g_variant_unref(v);
  } else
    attrs = g_strdup("");
  g_variant_get(secret, "(&o@ay@ay&s)", &session, &params, &value, &type);
  g_variant_unref(params);
  if (!session_ok(session, sender)) {
    error(inv, "org.freedesktop.Secret.Error.NoSession", "no such session");
    goto done;
  }
  bytes = g_variant_get_fixed_array(value, &n, 1);
  e = _swix(Keyring_Store, _INR(0, 5) | _OUT(0), replace ? 1L : 0L, label, attrs, bytes, (long)n,
            type, &id);
  if (e != NULL) {
    kr_error(inv, e);
    goto done;
  }
  say("CreateItem %ld (%s)", id, label);
  p = item_path((uint32_t)id);
  g_dbus_method_invocation_return_value(inv, g_variant_new("(oo)", p, "/"));
  g_free(p);
  emit("ItemCreated", (uint32_t)id);
done:
  g_variant_unref(value);
  g_variant_unref(secret);
  g_variant_unref(props);
  g_free(attrs);
}

static void collection_call(const char *sender, const char *method, GVariant *args,
                            GDBusMethodInvocation *inv)
{
  if (strcmp(method, "SearchItems") == 0) {
    GVariant *dict = g_variant_get_child_value(args, 0);

    g_dbus_method_invocation_return_value(inv, g_variant_new("(@ao)", search(dict)));
    g_variant_unref(dict);
  } else if (strcmp(method, "CreateItem") == 0)
    create_item(sender, args, inv);
  else if (strcmp(method, "Delete") == 0)
    error(inv, "org.freedesktop.DBus.Error.AccessDenied", "the login keyring cannot be deleted");
  else
    error(inv, "org.freedesktop.DBus.Error.UnknownMethod", method);
}

static void item_call(uint32_t id, const char *sender, const char *method, GVariant *args,
                      GDBusMethodInvocation *inv)
{
  const _kernel_oserror *e;

  if (strcmp(method, "GetSecret") == 0) {
    const char *session;
    GVariant   *s;

    g_variant_get(args, "(&o)", &session);
    if (!session_ok(session, sender))
      error(inv, "org.freedesktop.Secret.Error.NoSession", "no such session");
    else if ((s = secret_of(id, session)) == NULL)
      error(inv, unlocked() ? "org.freedesktop.Secret.Error.NoSuchObject"
                            : "org.freedesktop.Secret.Error.IsLocked", "the item cannot be read");
    else
      g_dbus_method_invocation_return_value(inv, g_variant_new("(@(oayays))", s));
  } else if (strcmp(method, "SetSecret") == 0) {
    const char   *session, *type;
    GVariant     *params, *value;
    gconstpointer bytes;
    gsize         n;

    g_variant_get(args, "((&o@ay@ay&s))", &session, &params, &value, &type);
    bytes = g_variant_get_fixed_array(value, &n, 1);
    if (!session_ok(session, sender))
      error(inv, "org.freedesktop.Secret.Error.NoSession", "no such session");
    else if ((e = _swix(Keyring_Modify, _INR(0, 3), 2L, (long)id, bytes, (long)n)) != NULL)
      kr_error(inv, e);
    else {
      g_dbus_method_invocation_return_value(inv, NULL);
      emit("ItemChanged", id);
    }
    g_variant_unref(params);
    g_variant_unref(value);
  } else if (strcmp(method, "Delete") == 0) {
    if ((e = _swix(Keyring_Delete, _IN(1), (long)id)) != NULL)
      kr_error(inv, e);
    else {
      say("Delete %u", (unsigned)id);
      g_dbus_method_invocation_return_value(inv, g_variant_new("(o)", "/"));
      emit("ItemDeleted", id);
    }
  } else
    error(inv, "org.freedesktop.DBus.Error.UnknownMethod", method);
}

/* data: NULL for the collection, else the item's id. */
static void login_call(GDBusConnection *c, const char *sender, const char *path,
                       const char *interface, const char *method, GVariant *args,
                       GDBusMethodInvocation *inv, gpointer data)
{
  (void)c; (void)interface;
  say("%s.%s on %s from %s", strrchr(interface, '.') + 1, method, path, sender);
  if (data == NULL)
    collection_call(sender, method, args, inv);
  else
    item_call((uint32_t)GPOINTER_TO_UINT(data), sender, method, args, inv);
}

static GVariant *times(uint32_t id, int which)
{
  uint64_t *t = (uint64_t *)kr_read(id, 4, NULL);
  uint64_t  v = t != NULL ? t[which] : 0;

  free(t);
  return g_variant_new_uint64(v);
}

static GVariant *login_get(GDBusConnection *c, const char *sender, const char *path,
                           const char *interface, const char *property, GError **e, gpointer data)
{
  uint32_t id = (uint32_t)GPOINTER_TO_UINT(data);

  (void)c; (void)sender; (void)path; (void)interface;
  if (strcmp(property, "Locked") == 0)
    return g_variant_new_boolean(!unlocked());
  if (id == 0) {
    if (strcmp(property, "Items") == 0)
      return all_items();
    if (strcmp(property, "Label") == 0)
      return g_variant_new_string("Login");
    if (strcmp(property, "Created") == 0 || strcmp(property, "Modified") == 0)
      return g_variant_new_uint64(0);
  } else {
    if (strcmp(property, "Attributes") == 0)
      return attributes_of(id);
    if (strcmp(property, "Label") == 0) {
      char     *l = kr_read(id, 0, NULL);
      GVariant *v = g_variant_new_string(l != NULL ? l : "");

      free(l);
      return v;
    }
    if (strcmp(property, "Created") == 0)
      return times(id, 0);
    if (strcmp(property, "Modified") == 0)
      return times(id, 1);
  }
  g_set_error(e, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY, "%s", property);
  return NULL;
}

static gboolean login_set(GDBusConnection *c, const char *sender, const char *path,
                          const char *interface, const char *property, GVariant *value,
                          GError **e, gpointer data)
{
  uint32_t               id = (uint32_t)GPOINTER_TO_UINT(data);
  const _kernel_oserror *x = NULL;

  (void)c; (void)sender; (void)path; (void)interface;
  if (id == 0) {
    g_set_error(e, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED, "the login keyring's label is fixed");
    return FALSE;
  }
  if (strcmp(property, "Label") == 0)
    x = _swix(Keyring_Modify, _INR(0, 3), 0L, (long)id, g_variant_get_string(value, NULL), 0L);
  else if (strcmp(property, "Attributes") == 0) {
    size_t n;
    char  *a = pairs(value, &n);

    x = _swix(Keyring_Modify, _INR(0, 3), 1L, (long)id, a, (long)n);
    g_free(a);
  } else {
    g_set_error(e, G_DBUS_ERROR, G_DBUS_ERROR_PROPERTY_READ_ONLY, "%s", property);
    return FALSE;
  }
  if (x != NULL) {
    g_set_error(e, G_DBUS_ERROR, G_DBUS_ERROR_FAILED, "%s", x->errmess);
    return FALSE;
  }
  emit("ItemChanged", id);
  return TRUE;
}

static const GDBusInterfaceVTable login_vtable = { login_call, login_get, login_set, { 0 } };

/* Subtrees: the collection (node NULL) and its items (node the id), at
 * collection/login; and at aliases, "default" the collection. */
static gchar **login_enumerate(GDBusConnection *c, const char *sender, const char *path, gpointer data)
{
  GPtrArray *a = g_ptr_array_new();
  long       id = 0;

  (void)c; (void)sender; (void)data;
  if (strcmp(path, ALIASES) == 0)
    g_ptr_array_add(a, g_strdup("default"));
  else
    while (_swix(Keyring_Search, _INR(0, 2) | _OUT(0), 0L, "", id, &id) == NULL && id != 0)
      g_ptr_array_add(a, g_strdup_printf("%ld", id));
  g_ptr_array_add(a, NULL);
  return (gchar **)g_ptr_array_free(a, FALSE);
}

/* The item's id a node names, 0 for the collection itself, or -1 for
 * nothing. */
static long login_node(const char *path, const char *node)
{
  char         *end;
  unsigned long n;

  if (strcmp(path, ALIASES) == 0)
    return node != NULL && strcmp(node, "default") == 0 ? 0 : -1;
  if (node == NULL)
    return 0;
  n = strtoul(node, &end, 10);
  return *end == '\0' && n != 0 && exists((uint32_t)n) ? (long)n : -1;
}

static GDBusInterfaceInfo **login_introspect(GDBusConnection *c, const char *sender, const char *path,
                                             const char *node, gpointer data)
{
  GPtrArray *a = g_ptr_array_new();
  long       id = login_node(path, node);

  (void)c; (void)sender; (void)data;
  if (id >= 0)
    g_ptr_array_add(a, g_dbus_interface_info_ref(iface(id == 0 ? IFACE "Collection" : IFACE "Item")));
  g_ptr_array_add(a, NULL);
  return (GDBusInterfaceInfo **)g_ptr_array_free(a, FALSE);
}

static const GDBusInterfaceVTable *login_dispatch(GDBusConnection *c, const char *sender, const char *path,
                                                  const char *interface, const char *node,
                                                  gpointer *out, gpointer data)
{
  long id = login_node(path, node);

  (void)c; (void)sender; (void)data;
  if (id < 0 || strcmp(interface, id == 0 ? IFACE "Collection" : IFACE "Item") != 0)
    return NULL;
  *out = GUINT_TO_POINTER((unsigned)id);
  return &login_vtable;
}

static const GDBusSubtreeVTable login_subtree = { login_enumerate, login_introspect, login_dispatch, { 0 } };

/* --- the bus ------------------------------------------------------------- */

static GMainLoop *loop;

static void acquired(GDBusConnection *c, const char *name, gpointer data)
{
  (void)c; (void)data;
  say("serving %s", name);
}

static void lost(GDBusConnection *c, const char *name, gpointer data)
{
  (void)data;
  fprintf(stderr, "keyringd: %s %s\n", name, c == NULL ? "(no session bus)" : "is someone else's");
  g_main_loop_quit(loop);
}

/* A client gone: its sessions go with it. */
static void owner_changed(GDBusConnection *c, const char *sender, const char *path, const char *interface,
                          const char *signal, GVariant *args, gpointer data)
{
  const char    *name, *old, *new;
  GHashTableIter it;
  gpointer       k, v;

  (void)c; (void)sender; (void)path; (void)interface; (void)signal; (void)data;
  g_variant_get(args, "(&s&s&s)", &name, &old, &new);
  if (*new != '\0' || name[0] != ':')
    return;
  g_hash_table_iter_init(&it, sessions);
  while (g_hash_table_iter_next(&it, &k, &v))
    if (strcmp(v, name) == 0)
      g_hash_table_iter_remove(&it);
}

int main(int argc, char **argv)
{
  GError *e = NULL;

  for (int i = 1; i < argc; i++)
    if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0)
      verbose = true;
    else {
      fprintf(stderr, "usage: keyringd [-v]\n"
                      "The Secret Service (org.freedesktop.secrets) on the session bus, over the Keyring module.\n");
      return 2;
    }
  if (_swix(Keyring_Status, _INR(0, 1), 0L, 0L) != NULL) {
    fprintf(stderr, "keyringd: the Keyring module is not loaded\n");
    return 1;
  }
  xml = g_dbus_node_info_new_for_xml(introspection, &e);
  if (xml == NULL || (bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &e)) == NULL) {
    fprintf(stderr, "keyringd: %s\n", e->message);
    return 1;
  }
  sessions = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
  if (!g_dbus_connection_register_object(bus, ROOT, iface(IFACE "Service"), &service_vtable, NULL, NULL, &e) ||
      !g_dbus_connection_register_subtree(bus, SESSIONS, &sessions_vtable, G_DBUS_SUBTREE_FLAGS_DISPATCH_TO_UNENUMERATED_NODES, NULL, NULL, &e) ||
      !g_dbus_connection_register_subtree(bus, COLLECTION, &login_subtree, G_DBUS_SUBTREE_FLAGS_DISPATCH_TO_UNENUMERATED_NODES, NULL, NULL, &e) ||
      !g_dbus_connection_register_subtree(bus, ALIASES, &login_subtree, G_DBUS_SUBTREE_FLAGS_DISPATCH_TO_UNENUMERATED_NODES, NULL, NULL, &e)) {
    fprintf(stderr, "keyringd: %s\n", e->message);
    return 1;
  }
  g_dbus_connection_signal_subscribe(bus, "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged",
                                     "/org/freedesktop/DBus", NULL, G_DBUS_SIGNAL_FLAGS_NONE,
                                     owner_changed, NULL, NULL);
  loop = g_main_loop_new(NULL, FALSE);
  g_bus_own_name_on_connection(bus, "org.freedesktop.secrets", G_BUS_NAME_OWNER_FLAGS_NONE,
                               acquired, lost, NULL, NULL);
  g_main_loop_run(loop);
  return 1;
}
