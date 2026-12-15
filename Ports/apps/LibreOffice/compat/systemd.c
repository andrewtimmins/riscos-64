/* libsystemd.so.0: D-Bus's two calls; no socket activation here. */
#define E __attribute__((visibility("default")))
E int sd_listen_fds(int unset) { (void)unset; return 0; }
E int sd_is_socket(int fd, int family, int type, int listening) { (void)fd; (void)family; (void)type; (void)listening; return 0; }
