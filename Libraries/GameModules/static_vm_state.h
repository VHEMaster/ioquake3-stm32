#ifndef STATIC_VM_STATE_H
#define STATIC_VM_STATE_H

enum {
    STATIC_VM_GAME,
    STATIC_VM_CGAME,
    STATIC_VM_UI,
    STATIC_VM_COUNT
};

void VM_StaticStateInit(void);
void VM_StaticStateReset(unsigned module);

#endif
