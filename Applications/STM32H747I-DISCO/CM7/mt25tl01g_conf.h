#ifndef MT25TL01G_CONF_H
#define MT25TL01G_CONF_H

#include "stm32h7xx_hal.h"

#define CONF_MT25TL01G_READ_ENHANCE      0
#define CONF_QSPI_ODS                   MT25TL01G_CR_ODS_15
#define CONF_QSPI_DUMMY_CLOCK           8U
/* The 0xEC quad I/O read uses ten cycles with the flash at its reset defaults. */
#define MT25TL01G_DUMMY_CYCLES_READ_QUAD 10U
#define MT25TL01G_DUMMY_CYCLES_READ      10U
#define MT25TL01G_DUMMY_CYCLES_READ_DTR  6U
#define MT25TL01G_DUMMY_CYCLES_READ_QUAD_DTR 8U

#endif
