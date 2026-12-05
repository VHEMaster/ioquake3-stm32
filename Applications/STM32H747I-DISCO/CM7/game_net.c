#include "qcommon/q_shared.h"
#include "qcommon/qcommon.h"

#include "board_network.h"
#include "lwip/netif.h"
#include "lwip/udp.h"

#define GAME_RX_QUEUE_SIZE 16U
#define NET_ENABLE_IPV4 1

typedef struct {
    struct pbuf *packet;
    netadr_t from;
} game_packet_t;

static game_packet_t rx_queue[GAME_RX_QUEUE_SIZE];
static unsigned int rx_read;
static unsigned int rx_count;
static struct udp_pcb *game_udp;
static cvar_t *net_enabled;
static cvar_t *net_port;

volatile uint32_t board_game_udp_dropped;

static void read_address(netadr_t *address, const ip4_addr_t *ip, uint16_t port)
{
    memset(address, 0, sizeof(*address));
    address->type = NA_IP;
    address->ip[0] = ip4_addr1(ip);
    address->ip[1] = ip4_addr2(ip);
    address->ip[2] = ip4_addr3(ip);
    address->ip[3] = ip4_addr4(ip);
    address->port = BigShort((short)port);
}

qboolean NET_IsLocalAddress(netadr_t address)
{
    return address.type == NA_LOOPBACK;
}

qboolean NET_CompareBaseAdrMask(netadr_t a, netadr_t b, int mask)
{
    if (a.type != b.type) {
        return qfalse;
    }
    if (a.type == NA_LOOPBACK) {
        return qtrue;
    }
    if (a.type != NA_IP) {
        return qfalse;
    }
    if (mask < 0 || mask > 32) {
        mask = 32;
    }

    const unsigned int bytes = (unsigned int)mask / 8U;
    const unsigned int remainder = (unsigned int)mask % 8U;
    if (memcmp(a.ip, b.ip, bytes) != 0) {
        return qfalse;
    }
    return !remainder || ((a.ip[bytes] ^ b.ip[bytes]) >> (8U - remainder)) == 0;
}

qboolean NET_CompareBaseAdr(netadr_t a, netadr_t b)
{
    return NET_CompareBaseAdrMask(a, b, -1);
}

qboolean NET_CompareAdr(netadr_t a, netadr_t b)
{
    return NET_CompareBaseAdr(a, b) && (a.type == NA_LOOPBACK || a.port == b.port);
}

const char *NET_AdrToString(netadr_t address)
{
    if (address.type == NA_IP) {
        return va("%u.%u.%u.%u", (unsigned int)address.ip[0], (unsigned int)address.ip[1],
                  (unsigned int)address.ip[2], (unsigned int)address.ip[3]);
    }
    return NET_IsLocalAddress(address) ? "loopback" : "unavailable";
}

const char *NET_AdrToStringwPort(netadr_t address)
{
    if (address.type == NA_IP) {
        return va("%u.%u.%u.%u:%u",
                  (unsigned int)address.ip[0], (unsigned int)address.ip[1],
                  (unsigned int)address.ip[2], (unsigned int)address.ip[3],
                  (unsigned int)(uint16_t)BigShort((short)address.port));
    }
    return NET_AdrToString(address);
}

qboolean Sys_IsLANAddress(netadr_t address)
{
    if (NET_IsLocalAddress(address) || address.type == NA_BROADCAST) {
        return qtrue;
    }
    if (address.type != NA_IP || !board_network_ready()) {
        return qfalse;
    }

    ip4_addr_t ip;
    IP4_ADDR(&ip, address.ip[0], address.ip[1], address.ip[2], address.ip[3]);
    const struct netif *netif = board_network_interface();
    return ip4_addr_netcmp(&ip, netif_ip4_addr(netif), netif_ip4_netmask(netif));
}

qboolean Sys_StringToAdr(const char *text, netadr_t *address, netadrtype_t family)
{
    ip4_addr_t ip;
    memset(address, 0, sizeof(*address));
    if ((family != NA_UNSPEC && family != NA_IP) || !ip4addr_aton(text, &ip)) {
        return qfalse;
    }
    read_address(address, &ip, 0);
    return qtrue;
}

void Sys_SendPacket(int length, const void *data, netadr_t to)
{
    if (game_udp == NULL || !board_network_ready() || length < 0 ||
        (unsigned int)length > MAX_MSGLEN || (to.type != NA_IP && to.type != NA_BROADCAST)) {
        return;
    }

    ip_addr_t ip;
    if (to.type == NA_BROADCAST) {
        IP_ADDR4(&ip, 255, 255, 255, 255);
    } else {
        IP_ADDR4(&ip, to.ip[0], to.ip[1], to.ip[2], to.ip[3]);
    }
    struct pbuf *packet = pbuf_alloc(PBUF_TRANSPORT, (u16_t)length, PBUF_RAM);
    if (packet != NULL) {
        if (pbuf_take(packet, data, (u16_t)length) == ERR_OK) {
            udp_sendto(game_udp, packet, &ip, (u16_t)BigShort((short)to.port));
        }
        pbuf_free(packet);
    }
}

static void read_udp(void *arg, struct udp_pcb *pcb, struct pbuf *packet,
                     const ip_addr_t *ip, u16_t port)
{
    (void)arg;
    (void)pcb;
    if (!IP_IS_V4(ip) || packet->tot_len >= MAX_MSGLEN || rx_count == GAME_RX_QUEUE_SIZE) {
        pbuf_free(packet);
        board_game_udp_dropped++;
        return;
    }
    game_packet_t *slot = &rx_queue[(rx_read + rx_count) % GAME_RX_QUEUE_SIZE];
    read_address(&slot->from, ip_2_ip4(ip), port);
    slot->packet = packet;
    rx_count++;
}

static game_packet_t take_packet(void)
{
    game_packet_t packet = rx_queue[rx_read];
    rx_read = (rx_read + 1U) % GAME_RX_QUEUE_SIZE;
    rx_count--;
    return packet;
}

static void clear_packets(void)
{
    while (rx_count != 0U) {
        pbuf_free(take_packet().packet);
    }
}

void NET_Shutdown(void)
{
    if (game_udp != NULL) {
        udp_remove(game_udp);
        game_udp = NULL;
    }
    clear_packets();
}

void NET_Config(qboolean enable)
{
    if (!enable || !(net_enabled->integer & NET_ENABLE_IPV4)) {
        NET_Shutdown();
        return;
    }
    if (game_udp != NULL) {
        return;
    }
    if (!board_network_init()) {
        Com_Printf("Ethernet initialization failed. Local play is available.\n");
        return;
    }

    const int port = net_port->integer;
    if (port < 0 || port > UINT16_MAX) {
        Com_Printf("Invalid UDP net_port %d.\n", port);
        return;
    }
    game_udp = udp_new_ip_type(IPADDR_TYPE_V4);
    if (game_udp == NULL || udp_bind(game_udp, IP4_ADDR_ANY, (u16_t)port) != ERR_OK) {
        NET_Shutdown();
        Com_Printf("Could not bind Quake UDP port %d.\n", port);
        return;
    }
    ip_set_option(game_udp, SOF_BROADCAST);
    udp_recv(game_udp, read_udp, NULL);
    Com_Printf("Ethernet UDP port %u.\n", (unsigned int)game_udp->local_port);
}

void NET_Restart_f(void)
{
    NET_Shutdown();
    net_enabled = Cvar_Get("net_enabled", "1", CVAR_LATCH | CVAR_ARCHIVE);
    net_port = Cvar_Get("net_port", "27960", CVAR_LATCH | CVAR_ARCHIVE);
    NET_Config(qtrue);
}

void NET_Init(void)
{
    Cvar_Get("stm32_ipv4", "", CVAR_ROM);
    Cmd_AddCommand("net_restart", NET_Restart_f);
    NET_Restart_f();
}

void NET_JoinMulticast6(void) {}
void NET_LeaveMulticast6(void) {}

void Sys_ShowIP(void)
{
    if (!board_network_ready()) {
        Com_Printf("Ethernet IPv4 unavailable. Waiting for link or DHCP.\n");
        return;
    }
    const struct netif *netif = board_network_interface();
    char ip[16], mask[16], gateway[16];
    ip4addr_ntoa_r(netif_ip4_addr(netif), ip, sizeof(ip));
    ip4addr_ntoa_r(netif_ip4_netmask(netif), mask, sizeof(mask));
    ip4addr_ntoa_r(netif_ip4_gw(netif), gateway, sizeof(gateway));
    Com_Printf("Ethernet IPv4 %s, netmask %s, gateway %s\n", ip, mask, gateway);
}

static void update_network(void)
{
    static uint32_t announced_ip;
    board_network_poll();
    uint32_t ip = 0;
    if (board_network_ready()) {
        ip = ip4_addr_get_u32(netif_ip4_addr(board_network_interface()));
    }

    if (ip != announced_ip) {
        announced_ip = ip;
        if (ip != 0U) {
            char text[16];
            ip4addr_ntoa_r(netif_ip4_addr(board_network_interface()), text, sizeof(text));
            Cvar_Set("stm32_ipv4", text);
            Sys_ShowIP();
        } else {
            Cvar_Set("stm32_ipv4", "");
            clear_packets();
            Com_Printf("Ethernet IPv4 lost. Waiting for link and DHCP.\n");
        }
    }
}

void NET_Sleep(int milliseconds)
{
    const uint32_t start = (uint32_t)Sys_Milliseconds();
    const uint32_t duration = milliseconds > 0 ? (uint32_t)milliseconds : 0U;
    for (;;) {
        if (game_udp != NULL) {
            update_network();
        }
        if (rx_count != 0U) {
            break;
        }
        const uint32_t elapsed = (uint32_t)Sys_Milliseconds() - start;
        if (elapsed >= duration) {
            return;
        }
        const uint32_t remaining = duration - elapsed;
        Sys_Sleep((int)(remaining < 2U ? remaining : 2U));
    }

    /* Dispatch outside lwIP, after releasing each pbuf. Com_Error can longjmp. */
    byte data[MAX_MSGLEN + 1];
    while (rx_count != 0U) {
        game_packet_t received = take_packet();
        msg_t message;
        MSG_Init(&message, data, sizeof(data));
        message.cursize = pbuf_copy_partial(received.packet, data, received.packet->tot_len, 0);
        pbuf_free(received.packet);
        if (com_sv_running->integer) {
            Com_RunAndTimeServerPacket(&received.from, &message);
        } else {
            CL_PacketEvent(received.from, &message);
        }
    }
}
