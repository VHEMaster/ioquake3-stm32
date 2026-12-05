#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "qcommon/q_shared.h"
#include "static_vm_state.h"

typedef struct {
    unsigned char *start;
    size_t size;
} vmSection_t;

typedef struct {
    vmSection_t data;
    vmSection_t bss;
    const unsigned char *initialData;
} vmState_t;

static vmState_t moduleStates[STATIC_VM_COUNT];
static qboolean stateInitialized;

#if defined(_WIN32)

static const char sectionNames[STATIC_VM_COUNT][2][IMAGE_SIZEOF_SHORT_NAME] = {
    [STATIC_VM_GAME] = {".ioqgd", ".ioqgb"},
    [STATIC_VM_CGAME] = {".ioqcd", ".ioqcb"},
    [STATIC_VM_UI] = {".ioqud", ".ioqub"}
};

static vmSection_t VM_FindImageSection(const char name[IMAGE_SIZEOF_SHORT_NAME])
{
    unsigned char *image = (unsigned char *)GetModuleHandleW(NULL);
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)image;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(image + dos->e_lfanew);
    const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);

    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++, section++) {
        if (memcmp(section->Name, name, IMAGE_SIZEOF_SHORT_NAME) == 0 &&
            (section->Characteristics & IMAGE_SCN_MEM_WRITE) != 0) {
            vmSection_t range = {image + section->VirtualAddress, section->Misc.VirtualSize};
            return range;
        }
    }

    Com_Error(ERR_FATAL, "Missing writable static VM section %.8s", name);
}

static void VM_GetModuleSections(unsigned module, vmState_t *state)
{
    state->data = VM_FindImageSection(sectionNames[module][0]);
    state->bss = VM_FindImageSection(sectionNames[module][1]);
}

#else

#define DECLARE_SECTIONS(module) \
    extern unsigned char ioq3_##module##_data_start[], ioq3_##module##_data_end[]; \
    extern const unsigned char ioq3_##module##_data_load[]; \
    extern unsigned char ioq3_##module##_bss_start[], ioq3_##module##_bss_end[]

DECLARE_SECTIONS(game);
DECLARE_SECTIONS(cgame);
DECLARE_SECTIONS(ui);

#define SECTION_ADDRESSES(module) { \
    ioq3_##module##_data_start, ioq3_##module##_data_end, \
    ioq3_##module##_bss_start, ioq3_##module##_bss_end, ioq3_##module##_data_load }

static const struct {
    unsigned char *dataStart, *dataEnd, *bssStart, *bssEnd;
    const unsigned char *dataLoad;
} sectionAddresses[STATIC_VM_COUNT] = {
    [STATIC_VM_GAME] = SECTION_ADDRESSES(game),
    [STATIC_VM_CGAME] = SECTION_ADDRESSES(cgame),
    [STATIC_VM_UI] = SECTION_ADDRESSES(ui)
};

static void VM_GetModuleSections(unsigned module, vmState_t *state)
{
    state->data.start = sectionAddresses[module].dataStart;
    state->data.size = (uintptr_t)sectionAddresses[module].dataEnd -
        (uintptr_t)sectionAddresses[module].dataStart;
    state->bss.start = sectionAddresses[module].bssStart;
    state->bss.size = (uintptr_t)sectionAddresses[module].bssEnd -
        (uintptr_t)sectionAddresses[module].bssStart;
    state->initialData = sectionAddresses[module].dataLoad;
}

#endif

void VM_StaticStateInit(void)
{
    if (stateInitialized) {
        return;
    }

    for (unsigned i = 0; i < STATIC_VM_COUNT; i++) {
        vmState_t *state = &moduleStates[i];
        VM_GetModuleSections(i, state);
#if !defined(IOQ3_PLATFORM_STM32)
        /* Capture the relocated initial values before any module can run. */
        unsigned char *initialData = malloc(state->data.size);
        if (!initialData) {
            Com_Error(ERR_FATAL, "Could not save initial state for static VM %u", i);
        }
        memcpy(initialData, state->data.start, state->data.size);
        state->initialData = initialData;
#endif
    }

    stateInitialized = qtrue;
}

void VM_StaticStateReset(unsigned module)
{
    const vmState_t *state = &moduleStates[module];
    memcpy(state->data.start, state->initialData, state->data.size);
    memset(state->bss.start, 0, state->bss.size);
}
