#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A single current context. The pixels returned by swgl_present are bottom-up ARGB8888. */
int swgl_open(int width, int height);
void swgl_close(void);
const uint32_t *swgl_present(int *stride);
const void *swgl_get_proc(const char *name);

#ifdef __cplusplus
}
#endif
