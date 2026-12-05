#ifndef BOARD_AUDIO_CONFIG_H
#define BOARD_AUDIO_CONFIG_H

/* Set to 0 to build the CM7 game without audio. */
#ifndef IOQ3_STM32_AUDIO_ENABLED
#define IOQ3_STM32_AUDIO_ENABLED 0
#endif

/* PCM buffered ahead of playback. Increase if the game spends longer in one frame. */
#ifndef IOQ3_STM32_AUDIO_BUFFER_MS
#define IOQ3_STM32_AUDIO_BUFFER_MS 1000U
#endif

#if IOQ3_STM32_AUDIO_ENABLED && (IOQ3_STM32_AUDIO_BUFFER_MS < 100 || IOQ3_STM32_AUDIO_BUFFER_MS > 2000)
#error "The STM32 audio buffer must be between 100 and 2000 ms"
#endif

#define BOARD_AUDIO_RATE 16000U
#define BOARD_AUDIO_FRAMES ((BOARD_AUDIO_RATE / 1000U) * IOQ3_STM32_AUDIO_BUFFER_MS)
#define BOARD_AUDIO_MIX_GUARD 256
#define BOARD_AUDIO_CACHE_BYTES (768U * 1024U)

/* The raw stream queue uses a power-of-two wrap mask. Cover one DMA ring. */
#if BOARD_AUDIO_FRAMES <= 2048
#define BOARD_AUDIO_RAW_SAMPLES 2048
#elif BOARD_AUDIO_FRAMES <= 4096
#define BOARD_AUDIO_RAW_SAMPLES 4096
#elif BOARD_AUDIO_FRAMES <= 8192
#define BOARD_AUDIO_RAW_SAMPLES 8192
#elif BOARD_AUDIO_FRAMES <= 16384
#define BOARD_AUDIO_RAW_SAMPLES 16384
#else
#define BOARD_AUDIO_RAW_SAMPLES 32768
#endif

#endif
