#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#define __MEMORY_MODULE_NO_WARNING_C
#endif

#include "MemoryModule.c"

#ifdef __MEMORY_MODULE_NO_WARNING_C
#undef _CRT_SECURE_NO_WARNINGS
#undef __MEMORY_MODULE_NO_WARNING_C
#endif
