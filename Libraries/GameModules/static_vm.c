#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"
#include "static_vm_state.h"

#define DECLARE_VM_MAIN(module) \
    intptr_t QDECL ioq3_##module##_vmMain(int command, int arg0, int arg1, int arg2, \
        int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11)

DECLARE_VM_MAIN(game);
DECLARE_VM_MAIN(cgame);
DECLARE_VM_MAIN(ui);

struct vm_s {
    const char *name;
    vmMainProc entryPoint;
    intptr_t (*systemCall)(intptr_t *);
    unsigned callLevel;
};

static const struct {
    const char *name;
    vmMainProc entryPoint;
} modules[] = {
    [STATIC_VM_GAME] = {"qagame", ioq3_game_vmMain},
    [STATIC_VM_CGAME] = {"cgame", ioq3_cgame_vmMain},
    [STATIC_VM_UI] = {"ui", ioq3_ui_vmMain}
};

static vm_t vmTable[ARRAY_LEN(modules)];
static vm_t *currentVM;
static qboolean forcedUnload;
static int debugLevel;

static void VM_Info_f(void)
{
    for (unsigned i = 0; i < ARRAY_LEN(vmTable); i++) {
        if (vmTable[i].entryPoint) {
            Com_Printf("%s : static baseq3\n", vmTable[i].name);
        }
    }
}

void VM_Init(void)
{
    VM_StaticStateInit();
    Cmd_AddCommand("vminfo", VM_Info_f);
}

void VM_Debug(int level)
{
    debugLevel = level;
}

vm_t *VM_Create(const char *module, intptr_t (*systemCalls)(intptr_t *), vmInterpret_t interpret)
{
    const char *game = Cvar_VariableString("fs_game");
    (void)interpret;

    if (!module || !*module || !systemCalls) {
        Com_Error(ERR_FATAL, "VM_Create: bad parms");
    }
    if (*game && Q_stricmp(game, "baseq3") != 0) {
        Com_Printf("Static game modules support baseq3. Requested fs_game: %s\n", game);
        return NULL;
    }

    for (unsigned i = 0; i < ARRAY_LEN(modules); i++) {
        if (Q_stricmp(module, modules[i].name) == 0) {
            vm_t *vm = &vmTable[i];
            if (!vm->entryPoint) {
                VM_StaticStateReset(i);
                vm->name = modules[i].name;
                vm->entryPoint = modules[i].entryPoint;
                vm->systemCall = systemCalls;
                Com_Printf("Loaded static baseq3 module: %s\n", vm->name);
            }
            return vm;
        }
    }
    return NULL;
}

void VM_Free(vm_t *vm)
{
    if (!vm) {
        return;
    }
    if (vm->callLevel && !forcedUnload) {
        Com_Error(ERR_FATAL, "VM_Free(%s) on running vm", vm->name);
    }
    if (currentVM == vm) {
        currentVM = NULL;
    }
    memset(vm, 0, sizeof(*vm));
}

void VM_Clear(void)
{
    for (unsigned i = 0; i < ARRAY_LEN(vmTable); i++) {
        VM_Free(&vmTable[i]);
    }
}

void VM_Forced_Unload_Start(void)
{
    forcedUnload = qtrue;
}

void VM_Forced_Unload_Done(void)
{
    forcedUnload = qfalse;
}

vm_t *VM_Restart(vm_t *vm, qboolean unpure)
{
    (void)unpure;
    if (!vm || !vm->entryPoint || vm->callLevel) {
        return NULL;
    }

    /* The server has delivered GAME_SHUTDOWN and will follow with GAME_INIT. */
    VM_StaticStateReset((unsigned)(vm - vmTable));
    return vm;
}

intptr_t VM_CallStatic(vm_t *vm, const int args[IOQ3_STATIC_VM_MAIN_ARGS])
{
    if (!vm || !vm->entryPoint) {
        Com_Error(ERR_FATAL, "VM_Call with NULL vm");
    }

    vm_t *previous = currentVM;
    currentVM = vm;
    vm->callLevel++;
    if (debugLevel) {
        Com_Printf("VM_Call(%s, %d)\n", vm->name, args[0]);
    }

    intptr_t result = vm->entryPoint(args[0], args[1], args[2], args[3], args[4],
        args[5], args[6], args[7], args[8], args[9], args[10], args[11], args[12]);
    vm->callLevel--;
    currentVM = previous;
    return result;
}

intptr_t VM_StaticSyscall(intptr_t *args)
{
    if (!currentVM || !currentVM->systemCall) {
        Com_Error(ERR_FATAL, "Static VM syscall outside a VM call");
    }
    return currentVM->systemCall(args);
}

void *VM_ArgPtr(intptr_t value)
{
    return VM_ExplicitArgPtr(currentVM, value);
}

void *VM_ExplicitArgPtr(vm_t *vm, intptr_t value)
{
    return vm ? (void *)value : NULL;
}
