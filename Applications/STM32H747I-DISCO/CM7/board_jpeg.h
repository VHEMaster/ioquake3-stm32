#ifndef BOARD_JPEG_H
#define BOARD_JPEG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool board_jpeg_decode(const uint8_t *input, size_t size, uint32_t width, uint32_t height,
                       unsigned int horizontal_sampling, unsigned int vertical_sampling,
                       uint8_t *rgba);

#endif
