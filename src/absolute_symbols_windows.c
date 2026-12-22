/* lld's MinGW driver has no --defsym, so the fixed addresses are set here. */
#define SMS_TEXT_(x) #x
#define SMS_TEXT(x) SMS_TEXT_(x)
#define SMS_ABSOLUTE(name, address)                                            \
	__asm__(".globl " SMS_TEXT(__USER_LABEL_PREFIX__) #name "\n"               \
	        ".set " SMS_TEXT(__USER_LABEL_PREFIX__) #name ", " #address "\n")

/* dsptask.c points a DSP task at this low-memory address. */
SMS_ABSOLUTE(lbl_80004600, 0x80004600);

#ifndef SMS_ECLIPSE_LINKED
/* COFF x64 does not resolve these optional weak data imports to null. */
SMS_ABSOLUTE(sPlayerAnimeDatas, 0);
SMS_ABSOLUTE(sPlayerAnimeInfos, 0);
SMS_ABSOLUTE(sPlayerAnimeInfosSize, 0);
#endif
