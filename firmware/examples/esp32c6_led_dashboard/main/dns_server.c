/*
 * SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "dns_server.h"

#include <string.h>
#include <sys/time.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

static const char *TAG = "dns_portal";

#define DNS_PORT 53
#define DNS_MAX_PACKET 512

static volatile bool s_running = false;
static TaskHandle_t s_task = NULL;
static uint32_t s_ap_ip_be = 0;

static size_t build_dns_reply(const uint8_t *query, size_t query_len, uint8_t *resp, size_t resp_cap)
{
    if (query_len < 12 || query_len + 16 > resp_cap) {
        return 0;
    }

    uint16_t flags = (uint16_t)((query[2] << 8) | query[3]);
    /* Only answer standard queries (QR == 0, OPCODE == 0). */
    if ((flags & 0xF800U) != 0) {
        return 0;
    }

    uint16_t qdcount = (uint16_t)((query[4] << 8) | query[5]);
    if (qdcount == 0) {
        return 0;
    }

    /* Walk the first question section safely to find its end. */
    size_t pos = 12;
    size_t labels = 0;
    while (pos < query_len) {
        uint8_t label_len = query[pos];
        if (label_len == 0) {
            pos++;
            break;
        }
        /* Reject DNS compression pointers in question name. */
        if ((label_len & 0xC0U) != 0 || labels++ > 64) {
            return 0;
        }
        pos += 1 + label_len;
    }

    /* Need 4 bytes for QTYPE (2) and QCLASS (2). */
    if (pos + 4 > query_len) {
        return 0;
    }
    size_t q_end = pos + 4;
    if (q_end + 16 > resp_cap) {
        return 0;
    }

    memcpy(resp, query, q_end);
    /* Header: QR=1, AA=1, RA=0, RCODE=0 */
    resp[2] = 0x84;
    resp[3] = 0x00;
    /* QDCOUNT = 1, ANCOUNT = 1, NSCOUNT = 0, ARCOUNT = 0 */
    resp[4] = 0x00;
    resp[5] = 0x01;
    resp[6] = 0x00;
    resp[7] = 0x01;
    resp[8] = 0x00;
    resp[9] = 0x00;
    resp[10] = 0x00;
    resp[11] = 0x00;

    /* Answer RR: pointer to query name (0xC00C), TYPE=A(1), CLASS=IN(1), TTL=60, RDLENGTH=4 */
    size_t idx = q_end;
    resp[idx++] = 0xC0;
    resp[idx++] = 0x0C;
    resp[idx++] = 0x00;
    resp[idx++] = 0x01;
    resp[idx++] = 0x00;
    resp[idx++] = 0x01;
    resp[idx++] = 0x00;
    resp[idx++] = 0x00;
    resp[idx++] = 0x00;
    resp[idx++] = 60;
    resp[idx++] = 0x00;
    resp[idx++] = 0x04;
    memcpy(&resp[idx], &s_ap_ip_be, 4);
    idx += 4;

    return idx;
}

static void dns_task(void *arg)
{
    (void)arg;
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "Failed to create DNS UDP socket");
        s_running = false;
        s_task = NULL;
        vTaskDelete(NULL);
        return;
    }

    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    struct timeval tv = {
        .tv_sec = 0,
        .tv_usec = 500000,
    };
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in bind_addr = {0};
    bind_addr.sin_family = AF_INET;
    bind_addr.sin_port = htons(DNS_PORT);
    bind_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr)) < 0) {
        ESP_LOGE(TAG, "Failed to bind UDP port 53");
        close(sock);
        s_running = false;
        s_task = NULL;
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Captive Portal DNS server listening on UDP/53");

    uint8_t rx[DNS_MAX_PACKET];
    uint8_t tx[DNS_MAX_PACKET];

    while (s_running) {
        struct sockaddr_in client_addr = {0};
        socklen_t client_len = sizeof(client_addr);
        int rx_len = recvfrom(sock, rx, sizeof(rx), 0, (struct sockaddr *)&client_addr, &client_len);
        if (rx_len <= 0) {
            continue;
        }

        size_t tx_len = build_dns_reply(rx, (size_t)rx_len, tx, sizeof(tx));
        if (tx_len > 0) {
            sendto(sock, tx, tx_len, 0, (struct sockaddr *)&client_addr, client_len);
        }
    }

    close(sock);
    ESP_LOGI(TAG, "Captive Portal DNS server stopped");
    s_task = NULL;
    vTaskDelete(NULL);
}

esp_err_t dns_server_start(uint32_t ap_ip_be)
{
    if (s_running) {
        return ESP_OK;
    }

    s_ap_ip_be = ap_ip_be;
    s_running = true;

    BaseType_t ok = xTaskCreate(dns_task, "dns_portal", 3072, NULL, 4, &s_task);
    if (ok != pdPASS) {
        s_running = false;
        s_task = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void dns_server_stop(void)
{
    if (!s_running && s_task == NULL) {
        return;
    }
    s_running = false;
    for (int i = 0; i < 20 && s_task != NULL; ++i) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
