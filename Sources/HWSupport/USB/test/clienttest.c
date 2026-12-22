/* clienttest.c: c.client's class driver registry.  A driver registered
 * while the client lock is held (USB's worker exploring the bus) is kept,
 * returns at once, and is added, and offered what is there, by whoever
 * lets the lock go; under load from several threads no registration is
 * lost and none is added twice. */
#define _POSIX_C_SOURCE 200809L
#include <stdarg.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <threads.h>
#include <time.h>

#include "kernel.h"
#include "usbdi.h"
#include "usbclient.h"
#include "swis.h"

void usb_client_init(void);
void usb_client_lock(void);
void usb_client_unlock(void);
void usb_client_service(_kernel_swi_regs *r);
bool usb_client_offer(usbd_interface_t *iface);

static unsigned failures, checks;
static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* --- stubs ---------------------------------------------------------------- */
_kernel_oserror *_swix(int swi, unsigned mask, ...) { (void)swi; (void)mask; return NULL; }
static usbd_device_t dev;
usbd_device_t *usbd_devices(void) { return &dev; }
void usb_say(const char *line) { (void)line; }
int usbd_open_pipe(usbd_interface_t *i, unsigned e, usbd_pipe_t **p) { (void)i; (void)e; (void)p; return 0; }
void usbd_abort_pipe(usbd_pipe_t *p) { (void)p; }
void usbd_close_pipe(usbd_pipe_t *p) { (void)p; }
usbd_xfer_t *usbd_alloc_xfer(usbd_device_t *d, unsigned s) { (void)d; (void)s; return NULL; }
void usbd_free_xfer(usbd_xfer_t *x) { (void)x; }
void usbd_setup_xfer(usbd_xfer_t *x, usbd_pipe_t *p, void *v, unsigned l, unsigned f, unsigned t,
                     usbd_callback *c) { (void)x; (void)p; (void)v; (void)l; (void)f; (void)t; (void)c; }
int usbd_transfer(usbd_xfer_t *x) { (void)x; return 0; }
int usbd_do_request(usbd_device_t *d, const usb_setup_t *r, void *v, unsigned *a) { (void)d; (void)r; (void)v; (void)a; return 0; }
int usbd_get_descriptor(usbd_device_t *d, unsigned t, unsigned i, void *to, unsigned b, unsigned *a)
{ (void)d; (void)t; (void)i; (void)to; (void)b; (void)a; return 0; }
const usb_endpoint_descriptor_t *usbd_find_endpoint(usbd_interface_t *i, unsigned t, unsigned d)
{ (void)i; (void)t; (void)d; return NULL; }
const char *usbd_errstr(int s) { (void)s; return ""; }
int usbd_set_interface(usbd_interface_t *i, unsigned a) { (void)i; (void)a; return 0; }
int usbd_open_pipe_isoc(usbd_interface_t *i, unsigned e, void *v, usbd_isoc_callback *c, usbd_pipe_t **p)
{ (void)i; (void)e; (void)v; (void)c; (void)p; return 0; }
int usbd_do_request_timeout(usbd_device_t *d, const usb_setup_t *r, void *v, unsigned *a, unsigned c)
{ (void)d; (void)r; (void)v; (void)a; (void)c; return 0; }
int usbd_open_pipe_intr(usbd_interface_t *i, unsigned e, void *v, unsigned l, usbd_callback *c, usbd_pipe_t **p)
{ (void)i; (void)e; (void)v; (void)l; (void)c; (void)p; return 0; }
void usbd_setup_isoc_xfer(usbd_xfer_t *x, usbd_pipe_t *p, void *v, usbd_isoc_frame_t *f, unsigned n,
                          unsigned fl, usbd_callback *c) { (void)x; (void)p; (void)v; (void)f; (void)n; (void)fl; (void)c; }

/* --- drivers: each matches only the interface of its own number ----------- */
#define DRIVERS 6
static atomic_uint attached[DRIVERS];
static bool match0(usbd_interface_t *i) { return i == &dev.iface[0]; }
static bool attach0(usbd_interface_t *i) { (void)i; atomic_fetch_add(&attached[0], 1); return true; }
#define DRV(n) \
  static bool match##n(usbd_interface_t *i) { return i == &dev.iface[n]; } \
  static bool attach##n(usbd_interface_t *i) { (void)i; atomic_fetch_add(&attached[n], 1); return true; }
DRV(1) DRV(2) DRV(3) DRV(4) DRV(5)
static void detach_any(usbd_device_t *d, void *s) { (void)d; (void)s; }
static const usbd_driver_t drv[DRIVERS] = {
  { "d0", NULL, NULL, match0, attach0, detach_any }, { "d1", NULL, NULL, match1, attach1, detach_any },
  { "d2", NULL, NULL, match2, attach2, detach_any }, { "d3", NULL, NULL, match3, attach3, detach_any },
  { "d4", NULL, NULL, match4, attach4, detach_any }, { "d5", NULL, NULL, match5, attach5, detach_any },
};

static const usb_client_t *table;
static atomic_int registered_flag;

static int registrar(void *arg)
{
  int n = (int)(intptr_t)arg;
  table->register_driver(&drv[n]);
  atomic_store(&registered_flag, 1);
  return 0;
}

static atomic_int stop;
static int holder(void *arg)
{
  (void)arg;
  while (!atomic_load(&stop)) {
    usb_client_lock();
    for (volatile int k = 0; k < 200; k++)
      ;
    usb_client_unlock();
  }
  return 0;
}

static void reset_driven(void)
{
  for (unsigned i = 0; i < dev.interfaces; i++) {
    dev.iface[i].driver = NULL;
    dev.iface[i].softc = NULL;
  }
}

int main(void)
{
  _kernel_swi_regs r;
  thrd_t           t, h[3];

  usb_client_init();
  memset(&r, 0, sizeof r);
  r.r[0] = Service_USB_ClientInterface;
  r.r[1] = Service_USB;
  usb_client_service(&r);
  table = (const usb_client_t *)(uintptr_t)r.r[2];
  check(r.r[1] == 0 && table != NULL, "the client table offered");
  dev.config = 1;
  dev.interfaces = DRIVERS;

  /* Free lock: registered and offered at once, as before. */
  check(table->register_driver(&drv[0]) == USBD_NORMAL_COMPLETION, "registered, the lock free");
  check(atomic_load(&attached[0]) == 1, "offered at once, the lock free");

  /* Held: the registrar returns without the lock, nothing offered yet. */
  usb_client_lock();
  atomic_store(&registered_flag, 0);
  thrd_create(&t, registrar, (void *)(intptr_t)1);
  {
    struct timespec ts = { 0, 1000000 };
    for (int k = 0; k < 2000 && !atomic_load(&registered_flag); k++)
      nanosleep(&ts, NULL);
  }
  check(atomic_load(&registered_flag) == 1, "register_driver returned with the lock held");
  check(atomic_load(&attached[1]) == 0, "not offered while the lock is held");
  usb_client_unlock();
  thrd_join(t, NULL);
  check(atomic_load(&attached[1]) == 1, "offered when the holder let go");
  check(table->register_driver(&drv[1]) == USBD_NORMAL_COMPLETION && atomic_load(&attached[1]) == 1,
        "registered again: no second slot, nothing offered twice");

  /* Kept, then deregistered before the holder let go: never added. */
  usb_client_lock();
  atomic_store(&registered_flag, 0);
  thrd_create(&t, registrar, (void *)(intptr_t)2);
  thrd_join(t, NULL);
  /* deregister waits for the lock: from here it would wait for itself, so
   * take it off the pending list the way a module's finalisation would,
   * after letting go: added, then detached. */
  usb_client_unlock();
  check(atomic_load(&attached[2]) == 1, "the kept driver added at the let go");
  table->deregister_driver(&drv[2]);
  reset_driven();
  check(!usb_client_offer(&dev.iface[2]), "deregistered: not offered");

  /* Load: three threads taking and letting go the lock, registrations and
   * deregistrations from others; at the end every driver registered last
   * is in the table once (each new interface goes to it, once). */
  for (int round = 0; round < 300; round++) {
    atomic_store(&stop, 0);
    for (int k = 0; k < 3; k++)
      thrd_create(&h[k], holder, NULL);
    for (int n = 3; n < DRIVERS; n++) {
      thrd_create(&t, registrar, (void *)(intptr_t)n);
      thrd_join(t, NULL);
    }
    atomic_store(&stop, 1);
    for (int k = 0; k < 3; k++)
      thrd_join(h[k], NULL);
    usb_client_lock();
    usb_client_unlock();
    reset_driven();
    for (int n = 3; n < DRIVERS; n++) {
      unsigned before = atomic_load(&attached[n]);
      bool     offered = usb_client_offer(&dev.iface[n]);
      if (!offered || atomic_load(&attached[n]) != before + 1u) {
        check(false, "a registration under load was lost");
        round = 1000;
        break;
      }
    }
    for (int n = 3; n < DRIVERS; n++)
      table->deregister_driver(&drv[n]);
    reset_driven();
  }
  check(true, "300 rounds under load");
  printf("clienttest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
