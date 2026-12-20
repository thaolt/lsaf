/* Keep the bundled fonts in read-only memory. No runtime asset paths or
 * conversion tools are needed. Mach-O prefixes external C names with "_". */
#if defined(__APPLE__)
.section __TEXT,__const
#define NAME(id) _##id
#elif defined(_WIN32)
.section .rdata,"dr"
#define NAME(id) id
#else
.section .rodata
#define NAME(id) id
#endif

#define STR_(x) #x
#define STR(x) STR_(x)

.balign 4
.globl NAME(lsaf_sans_data)
NAME(lsaf_sans_data):
.incbin STR(LSAF_FONTS/NotoSans-Regular.ttf)
L_sans_end:
.balign 4
.globl NAME(lsaf_sans_data_size)
NAME(lsaf_sans_data_size):
.long L_sans_end - NAME(lsaf_sans_data)

.balign 4
.globl NAME(lsaf_mono_data)
NAME(lsaf_mono_data):
.incbin STR(LSAF_FONTS/NotoSansMono-Regular.ttf)
L_mono_end:
.balign 4
.globl NAME(lsaf_mono_data_size)
NAME(lsaf_mono_data_size):
.long L_mono_end - NAME(lsaf_mono_data)

.incbin STR(LSAF_FONTS/OFL.txt)
#ifdef __ELF__
.section .note.GNU-stack,"",%progbits
#endif
