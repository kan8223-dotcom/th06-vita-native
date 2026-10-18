#pragma once
bool th06_vita_init();
bool th06_vita_running();
void th06_vita_presented();
void th06_vita_mkdir(const char* path);
void th06_vita_log(const char* format, ...) __attribute__((format(printf,1,2)));
void th06_vita_shutdown(int result);
// Pad in the PSP port's layout (psp/input.cpp), as TH_BUTTON_* bits.
unsigned short th06_vita_buttons();
extern "C" void th06_breadcrumb(const char* message);
