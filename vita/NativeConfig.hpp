#pragma once
#if !defined(__arm__) || !defined(__ARM_ARCH_7A__)
#error TH06 Vita requires the Vita ARMv7-A main CPU toolchain
#endif
#if defined(TH06_PS3) || defined(TH06_PSP) || defined(__PSP__) || defined(__mips__)
#error PSP/Allegrex/ME and PS3 platform paths must not be enabled in the native Vita build
#endif
#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Vita resources use the native little-endian path
#endif
static_assert(sizeof(void*) == 4, "Vita requires 32-bit ARM pointers");
static_assert(sizeof(float) == 4 && sizeof(double) == 8, "Unexpected floating-point ABI");
