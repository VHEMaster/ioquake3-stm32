#include "client/client.h"

int CIN_PlayCinematic(const char *name, int x, int y, int width, int height, int flags)
{
    (void)name;
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)flags;
    return -1;
}

e_status CIN_StopCinematic(int handle) { (void)handle; return FMV_EOF; }
e_status CIN_RunCinematic(int handle) { (void)handle; return FMV_EOF; }
void CIN_DrawCinematic(int handle) { (void)handle; }
void CIN_UploadCinematic(int handle) { (void)handle; }
void CIN_CloseAllVideos(void) {}
void CIN_SetLooping(int handle, qboolean loop) { (void)handle; (void)loop; }

void CIN_SetExtents(int handle, int x, int y, int width, int height)
{
    (void)handle;
    (void)x;
    (void)y;
    (void)width;
    (void)height;
}

/*
void CL_PlayCinematic_f(void)
{
    Com_Printf("Cinematics are disabled on STM32.\n");
}
*/

void SCR_DrawCinematic(void) {}
void SCR_RunCinematic(void) {}
void SCR_StopCinematic(void) {}
