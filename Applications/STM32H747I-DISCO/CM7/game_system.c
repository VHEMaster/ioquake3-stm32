#include <errno.h>
#include <stddef.h>

#include "client/client.h"
#include "board_console.h"
#include "board_platform.h"
#include "stm32h7xx_hal.h"
#include "swgl_display.h"


#include "stm32h747i_discovery.h"

extern unsigned char __ioq3_data_start[], __ioq3_data_end[], __ioq3_data_load[];
extern unsigned char __ioq3_bss_start[], __ioq3_bss_end[];
extern unsigned char __ioq3_heap_start[], __ioq3_heap_end[];

static unsigned char *heap_break;
#define GAME_SD_PATH "0:/ioquake3"

static char install_path[] = GAME_SD_PATH;
static char home_path[] = GAME_SD_PATH "/appdata";
static char no_store_path[] = "";

volatile enum {
    BOARD_GAME_IDLE,
    BOARD_GAME_INITIALIZING,
    BOARD_GAME_LOADING,
    BOARD_GAME_PLAYING,
    BOARD_GAME_QUIT,
    BOARD_GAME_ERROR
} board_game_stage;

volatile unsigned int board_game_frames;
char board_game_error[512];

static void game_halt(void) Q_NO_RETURN;

static void game_halt(void)
{
    for (;;) {
    }
}


typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
    GPIO_PinState active_state;
    int           q3_key;
    qboolean      was_pressed;
} board_key_map_t;

static board_key_map_t board_keys[] = {
    // Joystick directions -> Arrow keys (Active-Low on STM32H747I-DISCO)
    { GPIOK, GPIO_PIN_6, GPIO_PIN_RESET, K_UPARROW,    qfalse }, // JOY_UP
    { GPIOK, GPIO_PIN_3, GPIO_PIN_RESET, K_DOWNARROW,  qfalse }, // JOY_DOWN
    { GPIOK, GPIO_PIN_4, GPIO_PIN_RESET, K_LEFTARROW,  qfalse }, // JOY_LEFT
    { GPIOK, GPIO_PIN_5, GPIO_PIN_RESET, K_RIGHTARROW, qfalse }, // JOY_RIGHT

    // Joystick center button -> Enter
    { GPIOK, GPIO_PIN_2, GPIO_PIN_RESET, K_ENTER,      qfalse }, // JOY_SEL

    // Wake-up button (B2) -> Left Mouse Button (Active-High on PC13)
    { GPIOC, GPIO_PIN_13, GPIO_PIN_SET,  K_MOUSE1,     qfalse }  // BUTTON_WAKEUP
};

#define NUM_BOARD_KEYS (sizeof(board_keys) / sizeof(board_keys[0]))

void IN_BoardButtons_Init(void) {
    // Initialize Wake-up button (PC13) in polling mode
    BSP_PB_Init(BUTTON_WAKEUP, BUTTON_MODE_GPIO);

    // Initialize all 5 joystick directions (Up, Down, Left, Right, Sel) in polling mode
    BSP_JOY_Init(JOY1, JOY_MODE_GPIO, JOY_ALL);
}

void IN_PollBoardInputs(void) {
    int now = Sys_Milliseconds();

    for (unsigned int i = 0; i < NUM_BOARD_KEYS; i++) {
        GPIO_PinState pin_state = HAL_GPIO_ReadPin(board_keys[i].port, board_keys[i].pin);
        qboolean is_pressed = (pin_state == board_keys[i].active_state) ? qtrue : qfalse;

        // Only queue an event when the button transitions state
        if (is_pressed != board_keys[i].was_pressed) {
            Com_QueueEvent(now, SE_KEY, board_keys[i].q3_key, is_pressed, 0, NULL);
            board_keys[i].was_pressed = is_pressed;
        }
    }
}

void board_game_run(void)
{
  IN_BoardButtons_Init();
#ifdef IOQ3_STM32_GAME_XIP
    extern const volatile uint32_t __ioq3_xip_magic;
    const uint32_t magic = __ioq3_xip_magic;
    if (magic != 0x33514F49U) {
        Sys_Error("QSPI signature at 0x90000000: read 0x%08lX, expected 0x33514F49.",
                  (unsigned long)magic);
    }
#endif
    char command[] =
        "+set dedicated 0 +set sv_maxclients 1 +set bot_enable 0 "
        "+set r_vertexLight 1 +set r_dynamiclight 0 +set r_picmip 3 +set r_primitives 2 "
        "+set cg_drawGun 1 +set com_introplayed 1 "
        "+map pro-q3dm13";

    memcpy(__ioq3_data_start, __ioq3_data_load,
           (uintptr_t)__ioq3_data_end - (uintptr_t)__ioq3_data_start);
    memset(__ioq3_bss_start, 0, (uintptr_t)__ioq3_bss_end - (uintptr_t)__ioq3_bss_start);
    heap_break = __ioq3_heap_start;
    install_path[0] = home_path[0] = board_storage_volume()[0];

    board_game_stage = BOARD_GAME_INITIALIZING;
    puts("Starting ioquake3 on CM7...");
    Com_Init(command);

    board_game_stage = BOARD_GAME_LOADING;
    for (;;) {
      IN_PollBoardInputs();
        Com_Frame();
        const char *error = Cvar_VariableString("com_errorMessage");
        if (*error) {
            Sys_Error("%s", error);
        }
        if (clc.state == CA_ACTIVE) {
            board_game_stage = BOARD_GAME_PLAYING;
            board_game_frames++;
        }
    }
}

void *_sbrk(ptrdiff_t increment)
{
    if (heap_break == NULL ||
        increment > (ptrdiff_t)((uintptr_t)__ioq3_heap_end - (uintptr_t)heap_break) ||
        increment < -(ptrdiff_t)((uintptr_t)heap_break - (uintptr_t)__ioq3_heap_start)) {
        errno = ENOMEM;
        return (void *)-1;
    }

    void *previous = heap_break;
    heap_break += increment;
    return previous;
}

void Sys_Error(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(board_game_error, sizeof(board_game_error), format, arguments);
    va_end(arguments);
    board_game_stage = BOARD_GAME_ERROR;
    board_swgl_stop();
    board_console_error_line(board_game_error);
    game_halt();
}

void Sys_Quit(void)
{
    board_game_stage = BOARD_GAME_QUIT;
    game_halt();
}

int Sys_Milliseconds(void) { return (int)board_milliseconds(); }
void Sys_Sleep(int msec) { if (msec > 0) HAL_Delay((uint32_t)msec); }
void Sys_Print(const char *text) { board_console_write(text, strlen(text)); }
char *Sys_ConsoleInput(void) { return NULL; }
char *Sys_GetClipboardData(void) { return NULL; }
char *Sys_GetCurrentUser(void) { static char user[] = "Player"; return user; }
char *Sys_Cwd(void) { return install_path; }
char *Sys_DefaultInstallPath(void) { return install_path; }
char *Sys_DefaultHomeConfigPath(void) { return home_path; }
char *Sys_DefaultHomeDataPath(void) { return home_path; }
char *Sys_DefaultHomeStatePath(void) { return home_path; }
char *Sys_SteamPath(void) { return no_store_path; }
char *Sys_GogPath(void) { return no_store_path; }
char *Sys_MicrosoftStorePath(void) { return no_store_path; }

void Sys_GLimpSafeInit(void) {}
void Sys_GLimpInit(void) {}

void Sys_Init(void) { Cvar_Set("arch", PLATFORM_STRING); }
void Sys_InitPIDFile(const char *dir) { (void)dir; }
void Sys_RemovePIDFile(const char *dir) { (void)dir; }
void Sys_SetEnv(const char *name, const char *value) { (void)name; (void)value; }
qboolean Sys_LowPhysicalMemory(void) { return qtrue; }
cpuFeatures_t Sys_GetProcessorFeatures(void) { return 0; }

qboolean Sys_RandomBytes(byte *bytes, int length)
{
    (void)bytes;
    (void)length;
    return qfalse;
}

FILE *Sys_Mkfifo(const char *path)
{
    (void)path;
    return NULL;
}

qboolean Sys_OpenFolderInFileManager(const char *path, qboolean create)
{
    (void)path;
    (void)create;
    return qfalse;
}

qboolean Sys_DllExtension(const char *path)
{
    (void)path;
    return qfalse;
}
