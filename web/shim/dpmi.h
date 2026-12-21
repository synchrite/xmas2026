/* Just enough of DJGPP's <dpmi.h> for the web build: every call is a no-op that answers
   "nothing there", which is what the program already handles (no printer, no TSR, ...). */
#ifndef WEB_DPMI_H
#include <sys/movedata.h>
#define WEB_DPMI_H
typedef union {
    struct { unsigned long edi, esi, ebp, res, ebx, edx, ecx, eax; } d;
    struct { unsigned short di, di_hi, si, si_hi, bp, bp_hi, res, res_hi, bx, bx_hi, dx, dx_hi, cx, cx_hi, ax, ax_hi,
             flags, es, ds, fs, gs, ip, cs, sp, ss; } x;
    struct { unsigned char edi[4], esi[4], ebp[4], res[4], bl, bh, ebx_b2, ebx_b3, dl, dh, edx_b2, edx_b3,
             cl, ch, ecx_b2, ecx_b3, al, ah, eax_b2, eax_b3; } h;
} __dpmi_regs;
typedef struct { unsigned short offset16, segment; } __dpmi_raddr;
typedef struct { unsigned long handle, size, address; } __dpmi_meminfo;
static inline int __dpmi_int(int v, __dpmi_regs *r) { (void)v; (void)r; return 0; }
static inline int __dpmi_simulate_real_mode_procedure_retf(__dpmi_regs *r) { (void)r; return -1; }
static inline int __dpmi_allocate_dos_memory(int p, int *sel) { (void)p; *sel = 0; return -1; }
static inline int __dpmi_free_dos_memory(int sel) { (void)sel; return 0; }
static inline int __dpmi_set_real_mode_interrupt_vector(int v, __dpmi_raddr *a) { (void)v; (void)a; return 0; }
static inline int __dpmi_get_real_mode_interrupt_vector(int v, __dpmi_raddr *a) { (void)v; a->offset16 = a->segment = 0; return 0; }
static inline int __dpmi_physical_address_mapping(__dpmi_meminfo *m) { (void)m; return -1; }
static inline int __dpmi_free_physical_address_mapping(__dpmi_meminfo *m) { (void)m; return 0; }
typedef struct { unsigned long size, pm_offset; unsigned short pm_selector, rm_offset, rm_segment; } _go32_dpmi_seginfo;
#endif
