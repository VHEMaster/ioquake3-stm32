#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"

/* net_chan.c owns the queues for the local server and client. */
qboolean NET_IsLocalAddress(netadr_t address)
{
    return address.type == NA_LOOPBACK;
}

qboolean NET_CompareBaseAdrMask(netadr_t a, netadr_t b, int mask)
{
    (void)mask;
    return NET_IsLocalAddress(a) && NET_IsLocalAddress(b);
}

qboolean NET_CompareBaseAdr(netadr_t a, netadr_t b)
{
    return NET_CompareBaseAdrMask(a, b, -1);
}

qboolean NET_CompareAdr(netadr_t a, netadr_t b)
{
    return NET_CompareBaseAdr(a, b);
}

const char *NET_AdrToString(netadr_t address)
{
    return NET_IsLocalAddress(address) ? "loopback" : "unavailable";
}

const char *NET_AdrToStringwPort(netadr_t address)
{
    return NET_AdrToString(address);
}

qboolean Sys_IsLANAddress(netadr_t address)
{
    return NET_IsLocalAddress(address);
}

qboolean Sys_StringToAdr(const char *text, netadr_t *address, netadrtype_t family)
{
    (void)text;
    (void)family;
    memset(address, 0, sizeof(*address));
    return qfalse;
}

void Sys_SendPacket(int length, const void *data, netadr_t to)
{
    (void)length;
    (void)data;
    (void)to;
}

void NET_Sleep(int milliseconds)
{
    Sys_Sleep(milliseconds);
}

void NET_Init(void) {}
void NET_Shutdown(void) {}
void NET_Restart_f(void) {}
void NET_Config(qboolean enable) { (void)enable; }
void NET_JoinMulticast6(void) {}
void NET_LeaveMulticast6(void) {}
void Sys_ShowIP(void) { Com_Printf("Local game only.\n"); }
