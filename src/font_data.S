/* Keep the bundled fonts in read-only memory. No runtime asset paths or
 * conversion tools are needed. Mach-O prefixes external C names with "_". */
#if defined(__APPLE__)
.section __TEXT,__const
#define NAME(id) _##id
#elif defined(_WIN32)
.section .rdata,"dr"
#define NAME(id) id
#elif defined(__wasm__)
.section .rodata.lsaf_fonts,"",@
#define NAME(id) id
/* Only ".L" labels are private. Others are data symbols needing a size. */
#define L_sans_end .Lsans_end
#define L_mono_end .Lmono_end
#define L_emoji_end .Lemoji_end
#define L_icons_end .Licons_end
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
#ifdef __wasm__
.size lsaf_sans_data, L_sans_end - lsaf_sans_data
#endif
.balign 4
.globl NAME(lsaf_sans_data_size)
NAME(lsaf_sans_data_size):
.long L_sans_end - NAME(lsaf_sans_data)
#ifdef __wasm__
.size lsaf_sans_data_size, 4
#endif

.balign 4
.globl NAME(lsaf_mono_data)
NAME(lsaf_mono_data):
.incbin STR(LSAF_FONTS/NotoSansMono-Regular.ttf)
L_mono_end:
#ifdef __wasm__
.size lsaf_mono_data, L_mono_end - lsaf_mono_data
#endif
.balign 4
.globl NAME(lsaf_mono_data_size)
NAME(lsaf_mono_data_size):
.long L_mono_end - NAME(lsaf_mono_data)
#ifdef __wasm__
.size lsaf_mono_data_size, 4
#endif

.balign 4
.globl NAME(lsaf_icons_data)
NAME(lsaf_icons_data):
.incbin STR(LSAF_FONTS/Phosphor.ttf)
L_icons_end:
#ifdef __wasm__
.size lsaf_icons_data, L_icons_end - lsaf_icons_data
#endif
.balign 4
.globl NAME(lsaf_icons_data_size)
NAME(lsaf_icons_data_size):
.long L_icons_end - NAME(lsaf_icons_data)
#ifdef __wasm__
.size lsaf_icons_data_size, 4
#endif

.balign 4
.globl NAME(lsaf_emoji_data)
NAME(lsaf_emoji_data):
#ifdef LSAF_COLOR_EMOJI
.incbin STR(LSAF_FONTS/TwemojiMozilla.ttf)
#elif !defined(LSAF_NO_EMOJI)
.incbin STR(LSAF_FONTS/NotoEmoji-Regular.ttf)
#endif
L_emoji_end:
#ifdef __wasm__
.size lsaf_emoji_data, L_emoji_end - lsaf_emoji_data
#endif
.balign 4
.globl NAME(lsaf_emoji_data_size)
NAME(lsaf_emoji_data_size):
.long L_emoji_end - NAME(lsaf_emoji_data)
#ifdef __wasm__
.size lsaf_emoji_data_size, 4
#endif
#ifdef LSAF_COLOR_EMOJI
.incbin STR(LSAF_FONTS/Twemoji-LICENSE.txt)
#elif !defined(LSAF_NO_EMOJI)
.incbin STR(LSAF_FONTS/NotoEmoji-OFL.txt)
#endif

.incbin STR(LSAF_FONTS/Phosphor-LICENSE.txt)
.incbin STR(LSAF_FONTS/OFL.txt)
#ifdef __ELF__
.section .note.GNU-stack,"",%progbits
#endif
