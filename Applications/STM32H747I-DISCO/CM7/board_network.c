#include "board_network.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "lan8742.h"
#include "lwip/dhcp.h"
#include "lwip/etharp.h"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#include "stm32h7xx_hal.h"

#define ETH_BUFFER_SIZE 1536U
#define RX_SLOT_COUNT (ETH_RX_DESC_CNT + 2U)
#define LINK_POLL_MS 200U
#define LAN8742A_PHY_ID 0x0007C130U
#define ETH_DMA_BUFFER __attribute__((section(".eth_dma"), aligned(32)))

typedef struct rx_slot {
    uint8_t data[ETH_BUFFER_SIZE];
    struct rx_slot *next;
    uint16_t length;
    bool busy;
} rx_slot_t;

static ETH_DMADescTypeDef rx_descriptors[ETH_RX_DESC_CNT] ETH_DMA_BUFFER;
static ETH_DMADescTypeDef tx_descriptors[ETH_TX_DESC_CNT] ETH_DMA_BUFFER;
static rx_slot_t rx_slots[RX_SLOT_COUNT] ETH_DMA_BUFFER;
static uint8_t tx_buffer[ETH_BUFFER_SIZE] ETH_DMA_BUFFER;

static ETH_HandleTypeDef ethernet;
static lan8742_Object_t phy;
static struct netif ethernet_netif;
static uint8_t mac[6];
static bool initialized;
static bool dhcp_started;
static bool restart_mac;
static int32_t active_link;
static uint32_t next_link_poll;

volatile struct {
    int32_t init_status;
    int32_t phy_link;
    uint32_t phy_id;
    int32_t dhcp_start_status;
    uint32_t dhcp_attempts;
    uint32_t rx_frames;
    uint32_t tx_frames;
    uint32_t rx_dropped;
    uint32_t tx_errors;
} board_ethernet_status;

u32_t sys_now(void)
{
    return HAL_GetTick();
}

static void configure_pins(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_D2SRAM1_CLK_ENABLE();
    __HAL_RCC_ETH1MAC_CLK_ENABLE();
    __HAL_RCC_ETH1TX_CLK_ENABLE();
    __HAL_RCC_ETH1RX_CLK_ENABLE();

    GPIO_InitTypeDef pins = {
        .Pin = GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_7,
        .Mode = GPIO_MODE_AF_PP,
        .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_VERY_HIGH,
        .Alternate = GPIO_AF11_ETH
    };
    HAL_GPIO_Init(GPIOA, &pins); /* REF_CLK, MDIO, CRS_DV */
    pins.Pin = GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5;
    /* On MB1248, PC1 reaches Ethernet MDC with SB8 closed and SB21 open. */
    HAL_GPIO_Init(GPIOC, &pins); /* MDC, RXD0, RXD1 */
    pins.Pin = GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13;
    HAL_GPIO_Init(GPIOG, &pins); /* TX_EN, TXD1, TXD0 */
}

static void make_mac(void)
{
    const uint32_t uid[] = { HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2() };
    uint32_t hash = 2166136261U;
    for (size_t i = 0; i < sizeof(uid); i++) {
        hash = (hash ^ ((const uint8_t *)uid)[i]) * 16777619U;
    }
    mac[0] = 0x02U;
    mac[1] = (uint8_t)(uid[2] >> 24);
    for (size_t i = 0; i < sizeof(hash); i++) {
        mac[2 + i] = (uint8_t)(hash >> (8U * i));
    }
}

static bool init_mac(void)
{
    memset(rx_slots, 0, sizeof(rx_slots));
    ethernet = (ETH_HandleTypeDef) {
        .Instance = ETH,
        .Init = {
            .MACAddr = mac,
            .MediaInterface = HAL_ETH_RMII_MODE,
            .TxDesc = tx_descriptors,
            .RxDesc = rx_descriptors,
            .RxBuffLen = ETH_BUFFER_SIZE
        }
    };
    if (HAL_ETH_Init(&ethernet) != HAL_OK) {
        return false;
    }
    HAL_ETH_SetMDIOClockRange(&ethernet);
    return true;
}

static int32_t phy_read(uint32_t addr, uint32_t reg, uint32_t *value)
{
    return HAL_ETH_ReadPHYRegister(&ethernet, addr, reg, value) == HAL_OK ? 0 : -1;
}

static int32_t phy_write(uint32_t addr, uint32_t reg, uint32_t value)
{
    return HAL_ETH_WritePHYRegister(&ethernet, addr, reg, value) == HAL_OK ? 0 : -1;
}

static bool verify_phy_id(void)
{
    uint32_t id1, id2;
    if (phy_read(phy.DevAddr, LAN8742_PHYI1R, &id1) != 0 ||
        phy_read(phy.DevAddr, LAN8742_PHYI2R, &id2) != 0) {
        return false;
    }
    const uint32_t id = (id1 << 16) | (id2 & 0xffffU);
    board_ethernet_status.phy_id = id;
    return (id & ~((uint32_t)LAN8742_PHYI2R_REVISION_NBR)) == LAN8742A_PHY_ID;
}

static int32_t phy_tick(void)
{
    return (int32_t)HAL_GetTick();
}

void HAL_ETH_RxAllocateCallback(uint8_t **buffer)
{
    *buffer = NULL;
    for (size_t i = 0; i < RX_SLOT_COUNT; i++) {
        if (!rx_slots[i].busy) {
            rx_slots[i].busy = true;
            *buffer = rx_slots[i].data;
            return;
        }
    }
}

void HAL_ETH_RxLinkCallback(void **start, void **end, uint8_t *buffer, uint16_t length)
{
    rx_slot_t *slot = (rx_slot_t *)(buffer - offsetof(rx_slot_t, data));
    slot->length = length;
    slot->next = NULL;
    /* HAL clears the start after returning a frame, but leaves the old tail. */
    if (*start != NULL) {
        rx_slot_t *tail = *end;
        tail->next = slot;
    } else {
        *start = slot;
    }
    *end = slot;
}

static err_t eth_link_output(struct netif *netif, struct pbuf *packet)
{
    if (restart_mac || !netif_is_link_up(netif) || packet->tot_len > sizeof(tx_buffer)) {
        return ERR_IF;
    }
    pbuf_copy_partial(packet, tx_buffer, packet->tot_len, 0);

    ETH_BufferTypeDef buffer = { .buffer = tx_buffer, .len = packet->tot_len };
    ETH_TxPacketConfigTypeDef config = {
        .Attributes = ETH_TX_PACKETS_FEATURES_CRCPAD,
        .CRCPadCtrl = ETH_CRC_PAD_INSERT,
        .Length = packet->tot_len,
        .TxBuffer = &buffer
    };
    if (HAL_ETH_Transmit(&ethernet, &config, 3U) != HAL_OK) {
        board_ethernet_status.tx_errors++;
        restart_mac = true;
        return ERR_IF;
    }
    board_ethernet_status.tx_frames++;
    return ERR_OK;
}

static err_t ethernet_netif_init(struct netif *netif)
{
    netif->name[0] = 'e';
    netif->name[1] = 'n';
    memcpy(netif->hwaddr, mac, sizeof(mac));
    netif->hwaddr_len = sizeof(mac);
    netif->mtu = 1500;
    netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET;
    netif->output = etharp_output;
    netif->linkoutput = eth_link_output;
    return ERR_OK;
}

static void poll_rx(void)
{
    for (unsigned int n = 0; n < ETH_RX_DESC_CNT; n++) {
        void *frame = NULL;
        if (HAL_ETH_ReadData(&ethernet, &frame) != HAL_OK || frame == NULL) {
            break;
        }

        board_ethernet_status.rx_frames++;
        size_t length = 0;
        for (const rx_slot_t *slot = frame; slot != NULL; slot = slot->next) {
            length += slot->length;
        }
        uint32_t error = 0;
        HAL_ETH_GetRxDataErrorCode(&ethernet, &error);
        struct pbuf *packet = error == 0U && length <= ETH_BUFFER_SIZE && length >= 14U ?
                              pbuf_alloc(PBUF_RAW, (u16_t)length, PBUF_POOL) : NULL;
        size_t offset = 0;
        for (rx_slot_t *slot = frame; slot != NULL; ) {
            if (packet != NULL) {
                pbuf_take_at(packet, slot->data, slot->length, (u16_t)offset);
                offset += slot->length;
            }
            rx_slot_t *next = slot->next;
            slot->busy = false;
            slot = next;
        }
        if (packet == NULL) {
            board_ethernet_status.rx_dropped++;
        } else if (ethernet_netif.input(packet, &ethernet_netif) != ERR_OK) {
            pbuf_free(packet);
            board_ethernet_status.rx_dropped++;
        }
    }
}

static void stop_link(void)
{
    netif_set_link_down(&ethernet_netif);
    if (dhcp_started) {
        dhcp_stop(&ethernet_netif);
        dhcp_started = false;
    }
    netif_set_addr(&ethernet_netif, IP4_ADDR_ANY4, IP4_ADDR_ANY4, IP4_ADDR_ANY4);
    HAL_ETH_Stop(&ethernet);
    active_link = 0;
    restart_mac = true;
}

static bool start_link(int32_t link)
{
    if (restart_mac && !init_mac()) {
        return false;
    }

    ETH_MACConfigTypeDef config;
    if (HAL_ETH_GetMACConfig(&ethernet, &config) != HAL_OK) {
        return false;
    }
    config.Speed = link == LAN8742_STATUS_100MBITS_FULLDUPLEX ||
                   link == LAN8742_STATUS_100MBITS_HALFDUPLEX ? ETH_SPEED_100M : ETH_SPEED_10M;
    config.DuplexMode = link == LAN8742_STATUS_100MBITS_FULLDUPLEX ||
                        link == LAN8742_STATUS_10MBITS_FULLDUPLEX ? ETH_FULLDUPLEX_MODE : ETH_HALFDUPLEX_MODE;
    if (HAL_ETH_SetMACConfig(&ethernet, &config) != HAL_OK || HAL_ETH_Start(&ethernet) != HAL_OK) {
        restart_mac = true;
        return false;
    }
    restart_mac = false;
    active_link = link;
    netif_set_link_up(&ethernet_netif);
    return true;
}

bool board_network_init(void)
{
    if (initialized) {
        return true;
    }

    configure_pins();
    make_mac();
    if (!init_mac()) {
        board_ethernet_status.init_status = -1;
        return false;
    }

    lan8742_IOCtx_t bus = { .ReadReg = phy_read, .WriteReg = phy_write, .GetTick = phy_tick };
    if (LAN8742_RegisterBusIO(&phy, &bus) != LAN8742_STATUS_OK ||
        LAN8742_Init(&phy) != LAN8742_STATUS_OK || !verify_phy_id()) {
        board_ethernet_status.init_status = -2;
        puts("LAN8742A not detected. Check Ethernet bridges SB8/SB21 (UM2411).");
        return false;
    }
    if (LAN8742_StartAutoNego(&phy) != LAN8742_STATUS_OK) {
        board_ethernet_status.init_status = -4;
        return false;
    }

    lwip_init();
    if (netif_add(&ethernet_netif, IP4_ADDR_ANY4, IP4_ADDR_ANY4, IP4_ADDR_ANY4,
                  NULL, ethernet_netif_init, ethernet_input) == NULL) {
        board_ethernet_status.init_status = -3;
        return false;
    }
    netif_set_default(&ethernet_netif);
    netif_set_up(&ethernet_netif);
    initialized = true;
    next_link_poll = HAL_GetTick();
    board_ethernet_status.init_status = 1;
    return true;
}

void board_network_poll(void)
{
    if (!initialized) {
        return;
    }

    const uint32_t now = HAL_GetTick();
    if ((int32_t)(now - next_link_poll) >= 0) {
        next_link_poll = now + LINK_POLL_MS;
        int32_t link = LAN8742_GetLinkState(&phy);
        board_ethernet_status.phy_link = link;
        if (active_link && (link != active_link || restart_mac)) {
            stop_link();
        }
        if (!active_link && link >= LAN8742_STATUS_100MBITS_FULLDUPLEX &&
            link <= LAN8742_STATUS_10MBITS_HALFDUPLEX) {
            start_link(link);
        }
        if (active_link && !dhcp_started) {
            board_ethernet_status.dhcp_attempts++;
            const err_t status = dhcp_start(&ethernet_netif);
            board_ethernet_status.dhcp_start_status = status;
            dhcp_started = status == ERR_OK;
        }
    }

    if (active_link && !restart_mac) {
        poll_rx();
    }
    sys_check_timeouts();
}

bool board_network_ready(void)
{
    return initialized && active_link && !restart_mac && dhcp_supplied_address(&ethernet_netif);
}

const struct netif *board_network_interface(void)
{
    return initialized ? &ethernet_netif : NULL;
}
