/* linux/input.h: the few names weston's simple clients use (a key code
 * and the pointer's buttons), with Linux's values (input-event-codes.h),
 * which are what a RISC OS Wayland client is given (Doc.Plans.Wayland
 * 3.5).  The SDK has no Linux headers. */
#ifndef riscos64_linux_input_h
#define riscos64_linux_input_h
#define KEY_ESC    1
#define KEY_F11    87
#define BTN_LEFT   0x110
#define BTN_RIGHT  0x111
#define BTN_MIDDLE 0x112
#endif
