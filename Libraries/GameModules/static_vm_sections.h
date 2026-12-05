#ifndef STATIC_VM_SECTIONS_H
#define STATIC_VM_SECTIONS_H

#ifdef _MSC_VER
#if defined(QAGAME)
#pragma data_seg(".ioqgd")
#pragma bss_seg(".ioqgb")
#elif defined(CGAME)
#pragma data_seg(".ioqcd")
#pragma bss_seg(".ioqcb")
#elif defined(UI)
#pragma data_seg(".ioqud")
#pragma bss_seg(".ioqub")
#endif
#endif

#endif
