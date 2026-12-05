#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "game/g_public.h"
#include "cgame/cg_public.h"
#include "ui/ui_public.h"

static char gameDir[] = "baseq3";
static char modDir[] = "missionpack";
static char *activeGame = gameDir;
static vm_t *cgame;
static unsigned gameCalls, cgameCalls, uiCalls;

char *ioq3_game_COM_Parse(char **text);
char *ioq3_cgame_COM_Parse(char **text);
char *ioq3_ui_COM_Parse(char **text);

static void check(qboolean condition, const char *message);

static void check_parser_state(void)
{
    char gameText[] = "game";
    char cgameText[] = "cgame";
    char uiText[] = "ui";
    char *game = gameText;
    char *cgameInput = cgameText;
    char *ui = uiText;
    const char *gameToken = ioq3_game_COM_Parse(&game);
    const char *cgameToken = ioq3_cgame_COM_Parse(&cgameInput);
    const char *uiToken = ioq3_ui_COM_Parse(&ui);

    check(strcmp(gameToken, gameText) == 0 && strcmp(cgameToken, cgameText) == 0 &&
        strcmp(uiToken, uiText) == 0, "Modules share mutable parser state");
}

void QDECL Com_Error(int level, const char *format, ...)
{
    (void)level;
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

void QDECL Com_Printf(const char *format, ...)
{
    (void)format;
}

void Cmd_AddCommand(const char *name, xcommand_t handler)
{
    (void)name;
    (void)handler;
}

char *Cvar_VariableString(const char *name)
{
    if (strcmp(name, "fs_game") != 0) {
        Com_Error(ERR_FATAL, "Unexpected cvar: %s", name);
    }
    return activeGame;
}

static void check(qboolean condition, const char *message)
{
    if (!condition) {
        Com_Error(ERR_FATAL, "%s", message);
    }
}

static intptr_t probe_argv(intptr_t *args, intptr_t expected)
{
    check(args[0] == expected && args[1] == 0, "Unexpected argv opcode/index");
    check(args[2] != 0 && args[3] > 1 && args[4] == 0, "Invalid argv argument packing");
    check(VM_ArgPtr(args[2]) == (void *)args[2], "Native pointer was changed");
    ((char *)VM_ArgPtr(args[2]))[0] = '\0';
    return 0;
}

static intptr_t cgame_syscall(intptr_t *args)
{
    cgameCalls++;
    return probe_argv(args, CG_ARGV);
}

static intptr_t game_syscall(intptr_t *args)
{
    gameCalls++;
    check(VM_Call(cgame, CG_CONSOLE_COMMAND) == qfalse, "Nested cgame command failed");
    return probe_argv(args, G_ARGV);
}

static intptr_t ui_syscall(intptr_t *args)
{
    if (args[0] == UI_ARGV) {
        uiCalls++;
        return probe_argv(args, UI_ARGV);
    }

    /* Menu_Cache registers assets during the console-command probe. */
    return 0;
}

int main(void)
{
    VM_Init();
    check_parser_state();
    vm_t *game = VM_Create("qagame", game_syscall, VMI_COMPILED);
    cgame = VM_Create("cgame", cgame_syscall, VMI_BYTECODE);
    vm_t *ui = VM_Create("ui", ui_syscall, VMI_NATIVE);
    check(game && cgame && ui && game != cgame && game != ui && cgame != ui,
        "Expected three independent module handles");
    check(!VM_Create("unknown", ui_syscall, VMI_NATIVE), "Unknown module resolved");

    check(VM_Call(ui, UI_GETAPIVERSION) == 4, "Unexpected baseq3 UI API version");
    check(VM_Call(game, GAME_CONSOLE_COMMAND) == qfalse, "qagame command failed");
    check(VM_Call(ui, UI_CONSOLE_COMMAND, 100) == qfalse, "UI command failed");
    check(gameCalls == 1 && cgameCalls == 1 && uiCalls == 1, "Incorrect syscall routing");
    check(!VM_ArgPtr(1), "VM context leaked after dispatch");

    check(VM_Restart(game, qtrue) == game, "Game failed to restart in place");
    VM_Clear();
    check(VM_Create("qagame", game_syscall, VMI_NATIVE) == game, "Failed to recreate qagame");
    activeGame = modDir;
    check(!VM_Create("qagame", game_syscall, VMI_NATIVE), "Accepted a non-baseq3 fs_game");
    VM_Clear();
    return EXIT_SUCCESS;
}
