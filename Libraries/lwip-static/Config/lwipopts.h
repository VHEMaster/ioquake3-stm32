#ifndef LWIPOPTS_H
#define LWIPOPTS_H

/* Bare-metal raw API. Ethernet input and timers run in the CM7 main loop. */
#define NO_SYS                       1
#define SYS_LIGHTWEIGHT_PROT          0
#define LWIP_IPV4                    1
#define LWIP_IPV6                    0
#define LWIP_ETHERNET                1
#define LWIP_ARP                     1
#define LWIP_ICMP                    1
#define LWIP_DHCP                    1
#define LWIP_DNS                     1
#define LWIP_TCP                     1
#define LWIP_UDP                     1
#define LWIP_SOCKET                  0
#define LWIP_NETCONN                 0
#define MEM_ALIGNMENT                4
#define MEM_SIZE                     (16 * 1024)
#define PBUF_POOL_SIZE               24
#define PBUF_POOL_BUFSIZE            1536
#define LWIP_STATS                   1

#endif
