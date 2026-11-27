/* The vDSO's symbols, at the version Linux's AArch64 vDSO gives them
 * (vdso/vdso; glibc and Go look them up by it). */
LINUX_2.6.39 {
  global:
    __kernel_clock_gettime;
    __kernel_gettimeofday;
    __kernel_clock_getres;
  local: *;
};
