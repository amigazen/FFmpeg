/*
 * ahi.h - the part of ahi.device's interface that FFreeplay uses.  See the AHI
 * developer documentation (Martin Blom); the NDK has no header for it.
 */
#ifndef FFREEPLAY_AHI_H
#define FFREEPLAY_AHI_H
#include <exec/io.h>

struct AHIRequest {
    struct IOStdReq ahir_Std;
    UWORD ahir_Version;                 /* 4 */
    UWORD ahir_Pad1;
    ULONG ahir_Private[2];
    ULONG ahir_Type;
    ULONG ahir_Frequency;
    LONG ahir_Volume;                   /* 0x10000 is full */
    LONG ahir_Position;                 /* 0x8000 is the centre */
    struct AHIRequest *ahir_Link;       /* play right after this one */
};
#define AHI_NAME "ahi.device"
#define AHI_M16S 1
#define AHI_S16S 3
#endif
