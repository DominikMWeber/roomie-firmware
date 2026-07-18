/** @file coap_comm.c
 *
 * @brief CoAP-based peer-to-peer signaling for call negotiation.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "coap_comm.h"

#include <errno.h>
#include <string.h>

#include <lwip/sockets.h>

#include <esp_netif.h>
#include <esp_timer.h>

#define APP_LOG_TAG "network.coap_comm"
#include "logging/app_log.h"

/* ###### Private defines ###### */

#define COAP_MULTICAST_ADDR "224.0.1.187"
#define COAP_PORT           5683

/* CoAP header byte 0: Ver=1 | Type=NON | TKL=0 → 0x50 */
#define COAP_HDR_VER_NON    0x50
#define COAP_CODE_POST      0x02
#define COAP_PAYLOAD_MARKER 0xFF

/* Payload bytes identifying message type on the /call resource */
#define PAYLOAD_CALLING 'C'
#define PAYLOAD_ACCEPT  'A'
#define PAYLOAD_REJECT  'R'

/* Fire SERVER_TIMEOUT this long after sending CALLING with no response */
#define CALL_TIMEOUT_MS 30000UL

/* ###### Private variables ###### */

static int                sock       = -1;
static struct sockaddr_in mcast_addr = {};
static uint16_t           msg_id     = 0;
static bool               connected  = false;

static char local_ip_str[16] = {0};

static volatile bool     event_pending = false;
static coap_comm_event_t pending_event = {};

static const coap_comm_callbacks_t* callbacks = NULL;

static bool     calling_pending    = false;
static uint32_t calling_sent_at_ms = 0;

/* ###### Private functions ###### */

static uint32_t get_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000LL);
}

static void get_local_ip_str(char* buf, size_t buf_len)
{
    esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif == NULL)
    {
        buf[0] = '\0';
        return;
    }

    esp_netif_ip_info_t ip_info = {};
    if (esp_netif_get_ip_info(netif, &ip_info) != ESP_OK)
    {
        buf[0] = '\0';
        return;
    }

    esp_ip4addr_ntoa(&ip_info.ip, buf, (int)buf_len);
}

/**
 * @brief Build a CoAP NON POST message with a single Uri-Path segment and
 *        one-byte payload. Path length must be ≤ 12 (fits in the 4-bit
 *        option-length nibble without extension).
 *
 * @return Number of bytes written to buf, or -1 on error.
 */
static int build_coap_post(uint8_t* buf, size_t buf_len, const char* path,
                           uint8_t payload_byte)
{
    size_t path_len = strlen(path);
    /* header(4) + option-byte(1) + path(path_len) + marker(1) + payload(1) */
    size_t total = 7 + path_len;

    if (total > buf_len || path_len > 12)
    {
        return -1;
    }

    buf[0] = COAP_HDR_VER_NON;
    buf[1] = COAP_CODE_POST;
    buf[2] = (uint8_t)(msg_id >> 8);
    buf[3] = (uint8_t)(msg_id & 0xFF);
    msg_id++;

    /* Uri-Path option: delta = 11, length = path_len, both fit in one nibble */
    buf[4] = (uint8_t)((11 << 4) | path_len);
    memcpy(buf + 5, path, path_len);

    buf[5 + path_len] = COAP_PAYLOAD_MARKER;
    buf[6 + path_len] = payload_byte;

    return (int)total;
}

/**
 * @brief Parse an incoming CoAP POST message.
 *
 * Extracts the first Uri-Path option segment into path_buf and the first
 * payload byte into payload_out. Handles extended delta/length encodings
 * so non-path options with large numbers don't break parsing.
 *
 * @return 0 on success, -1 if the message is not a valid CoAP POST.
 */
static int parse_coap_post(const uint8_t* buf, size_t len, char* path_buf,
                           size_t path_buf_len, uint8_t* payload_out)
{
    if (len < 4)
    {
        return -1;
    }

    uint8_t ver  = buf[0] >> 6;
    uint8_t tkl  = buf[0] & 0x0F;
    uint8_t code = buf[1];

    if (ver != 1 || code != COAP_CODE_POST)
    {
        return -1;
    }

    size_t pos = 4 + tkl;
    if (pos > len)
    {
        return -1;
    }

    uint16_t opt_num = 0;
    path_buf[0]      = '\0';

    while (pos < len && buf[pos] != COAP_PAYLOAD_MARKER)
    {
        uint8_t  opt_byte = buf[pos++];
        uint16_t delta    = (opt_byte >> 4) & 0x0F;
        uint16_t opt_len  = opt_byte & 0x0F;

        if (delta == 13)
        {
            if (pos >= len)
            {
                return -1;
            }
            delta = (uint16_t)(buf[pos++] + 13);
        }
        else if (delta == 14)
        {
            if (pos + 1 >= len)
            {
                return -1;
            }
            delta = (uint16_t)(((uint16_t)buf[pos] << 8) | buf[pos + 1]) + 269;
            pos += 2;
        }

        if (opt_len == 13)
        {
            if (pos >= len)
            {
                return -1;
            }
            opt_len = (uint16_t)(buf[pos++] + 13);
        }
        else if (opt_len == 14)
        {
            if (pos + 1 >= len)
            {
                return -1;
            }
            opt_len =
                (uint16_t)(((uint16_t)buf[pos] << 8) | buf[pos + 1]) + 269;
            pos += 2;
        }

        opt_num += delta;

        /* Uri-Path option number is 11; capture only the first segment */
        if (opt_num == 11 && path_buf[0] == '\0')
        {
            size_t copy_len =
                (opt_len < path_buf_len - 1) ? opt_len : path_buf_len - 1;
            memcpy(path_buf, buf + pos, copy_len);
            path_buf[copy_len] = '\0';
        }

        if (pos + opt_len > len)
        {
            return -1;
        }
        pos += opt_len;
    }

    if (pos >= len || buf[pos] != COAP_PAYLOAD_MARKER)
    {
        return -1;
    }
    pos++;
    if (pos >= len)
    {
        return -1;
    }

    *payload_out = buf[pos];
    return 0;
}

/**
 * @brief Enqueue one event. If the single-slot buffer is occupied, drop and
 * notify.
 */
static void enqueue_event(coap_comm_event_type_t type, coap_ipv4_t remote_ip,
                          bool has_remote_ip)
{
    if (event_pending)
    {
        if (callbacks != NULL && callbacks->on_event_dropped != NULL)
        {
            callbacks->on_event_dropped(type);
        }
        return;
    }

    pending_event.type          = type;
    pending_event.remote_ip     = remote_ip;
    pending_event.has_remote_ip = has_remote_ip;
    event_pending               = true;
}

/**
 * @brief Dispatch one pending event to the registered application callback.
 */
static void dispatch_pending_event(void)
{
    if (!event_pending)
    {
        return;
    }
    event_pending = false;

    if (callbacks != NULL && callbacks->on_event != NULL)
    {
        callbacks->on_event(&pending_event);
    }
}

/* ###### Public function implementation ###### */

void coap_comm_init(void)
{
    get_local_ip_str(local_ip_str, sizeof(local_ip_str));
    APP_LOGI("CoAP comm initialized (local IP: %s)", local_ip_str);
}

bool coap_comm_connect(void)
{
    /* Close existing socket on reconnect. */
    if (sock >= 0)
    {
        close(sock);
        sock      = -1;
        connected = false;
    }

    get_local_ip_str(local_ip_str, sizeof(local_ip_str));

    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0)
    {
        APP_LOGE("Failed to create CoAP socket");
        return false;
    }

    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    struct sockaddr_in bind_addr = {};
    bind_addr.sin_family         = AF_INET;
    bind_addr.sin_port           = htons(COAP_PORT);
    bind_addr.sin_addr.s_addr    = INADDR_ANY;

    if (bind(sock, (struct sockaddr*)&bind_addr, sizeof(bind_addr)) < 0)
    {
        APP_LOGE("Failed to bind CoAP socket to port %d", COAP_PORT);
        close(sock);
        sock = -1;
        return false;
    }

    /* Join multicast group on the WiFi interface. */
    struct ip_mreq mreq       = {};
    mreq.imr_multiaddr.s_addr = inet_addr(COAP_MULTICAST_ADDR);
    mreq.imr_interface.s_addr = inet_addr(local_ip_str);

    if (setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) <
        0)
    {
        APP_LOGE("Failed to join CoAP multicast group");
        close(sock);
        sock = -1;
        return false;
    }

    /* Don't loop own multicast packets back to this socket. */
    uint8_t loop = 0;
    setsockopt(sock, IPPROTO_IP, IP_MULTICAST_LOOP, &loop, sizeof(loop));

    /* Send multicast packets on the WiFi interface. */
    struct in_addr iface = {};
    iface.s_addr         = inet_addr(local_ip_str);
    setsockopt(sock, IPPROTO_IP, IP_MULTICAST_IF, &iface, sizeof(iface));

    /* Destination for all outgoing signaling. */
    mcast_addr.sin_family      = AF_INET;
    mcast_addr.sin_port        = htons(COAP_PORT);
    mcast_addr.sin_addr.s_addr = inet_addr(COAP_MULTICAST_ADDR);

    connected = true;
    APP_LOGI("CoAP socket ready (multicast %s:%d)", COAP_MULTICAST_ADDR,
             COAP_PORT);
    return true;
}

int coap_comm_publish(coap_comm_tx_type_t type)
{
    if (!connected || sock < 0)
    {
        return COAP_COMM_ERROR;
    }

    const char* path    = NULL;
    uint8_t     payload = 0;

    switch (type)
    {
    case COAP_COMM_TX_CALLING:
        path               = "call";
        payload            = PAYLOAD_CALLING;
        calling_pending    = true;
        calling_sent_at_ms = get_ms();
        break;
    case COAP_COMM_TX_ACCEPT:
        path            = "call";
        payload         = PAYLOAD_ACCEPT;
        calling_pending = false;
        break;
    case COAP_COMM_TX_REJECT:
        path            = "call";
        payload         = PAYLOAD_REJECT;
        calling_pending = false;
        break;
    default:
        APP_LOGW("Invalid CoAP publish type");
        return COAP_COMM_ERROR;
    }

    uint8_t buf[32] = {0};
    int     len     = build_coap_post(buf, sizeof(buf), path, payload);
    if (len < 0)
    {
        return COAP_COMM_ERROR;
    }

    int sent = sendto(sock, buf, (size_t)len, 0, (struct sockaddr*)&mcast_addr,
                      sizeof(mcast_addr));
    if (sent < 0)
    {
        APP_LOGE("CoAP sendto failed (errno=%d)", errno);
        return COAP_COMM_ERROR;
    }

    APP_LOGI("CoAP TX: path=%s payload=%c", path, (char)payload);
    return COAP_COMM_OK;
}

void coap_comm_loop_update(void)
{
    if (!connected || sock < 0)
    {
        return;
    }

    /* Fire SERVER_TIMEOUT if CALLING went unanswered. */
    if (calling_pending && (get_ms() - calling_sent_at_ms >= CALL_TIMEOUT_MS))
    {
        calling_pending = false;
        APP_LOGW("CoAP: CALLING timed out — no response from peer");
        coap_ipv4_t no_ip = {};
        enqueue_event(COAP_COMM_EVT_SERVER_TIMEOUT, no_ip, false);
    }

    /* Poll for one incoming CoAP message (non-blocking). */
    uint8_t            buf[128] = {0};
    struct sockaddr_in src_addr = {};
    socklen_t          src_len  = sizeof(src_addr);

    int len = recvfrom(sock, buf, sizeof(buf), MSG_DONTWAIT,
                       (struct sockaddr*)&src_addr, &src_len);

    if (len < 0)
    {
        /* EAGAIN / EWOULDBLOCK = no data ready, not an error. */
        if (errno != EAGAIN && errno != EWOULDBLOCK)
        {
            APP_LOGW("CoAP recvfrom error (errno=%d)", errno);
        }
        dispatch_pending_event();
        return;
    }

    /* Filter own messages by source IP. */
    uint8_t* b = (uint8_t*)&src_addr.sin_addr.s_addr;
    char     src_ip_str[16];
    snprintf(src_ip_str, sizeof(src_ip_str), "%d.%d.%d.%d", b[0], b[1], b[2],
             b[3]);

    if (strcmp(src_ip_str, local_ip_str) == 0)
    {
        dispatch_pending_event();
        return;
    }

    /* Parse the CoAP message. */
    char    path[16] = {0};
    uint8_t payload  = 0;

    if (parse_coap_post(buf, (size_t)len, path, sizeof(path), &payload) != 0)
    {
        dispatch_pending_event();
        return;
    }

    coap_ipv4_t remote_ip = {.bytes = {b[0], b[1], b[2], b[3]}};

    APP_LOGI("CoAP RX: src=%s path=%s payload=%c", src_ip_str, path,
             (char)payload);

    /* Map resource + payload to application event. */
    if (strcmp(path, "call") == 0)
    {
        switch (payload)
        {
        case PAYLOAD_CALLING:
            /* Cancel our own outgoing timeout if we're also calling. */
            calling_pending = false;
            enqueue_event(COAP_COMM_EVT_PEER_REQUEST, remote_ip, true);
            break;
        case PAYLOAD_ACCEPT:
            calling_pending = false;
            enqueue_event(COAP_COMM_EVT_PEER_ACCEPT, remote_ip, true);
            break;
        case PAYLOAD_REJECT:
            calling_pending = false;
            enqueue_event(COAP_COMM_EVT_PEER_REJECT, remote_ip, true);
            break;
        default:
            break;
        }
    }

    dispatch_pending_event();
}

bool coap_comm_is_connected(void) { return connected; }

void coap_comm_register_callbacks(const coap_comm_callbacks_t* cb)
{
    callbacks = cb;
}
