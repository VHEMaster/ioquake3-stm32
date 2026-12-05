#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* A single current context. swgl_present returns ARGB8888, in LCD row order
   on STM32 and in OpenGL row order on desktop. */
int swgl_open(int width, int height);
void swgl_close(void);
const unsigned int *swgl_present(int *stride);
const void *swgl_get_proc(const char *name);

#ifdef __cplusplus
}
#endif
