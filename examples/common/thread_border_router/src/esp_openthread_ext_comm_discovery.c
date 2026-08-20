/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Discover Border Agents that can accept an external Commissioner connection. */

#include <string.h>

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_openthread_ext_comm_discovery.h"
#include "mdns.h"

#define EXT_COMM_DISCOVERY_TAG "ot_ext_comm"
#define EXT_COMM_DISCOVERY_MAX_PEERS 16
#define MESHCOP_MDNS_SERVICE "_meshcop"
#define MESHCOP_E_MDNS_SERVICE "_meshcop-e"
#define MESHCOP_MDNS_PROTO "_udp"

typedef enum {
    EXT_COMM_SERVICE_MESHCOP,
    EXT_COMM_SERVICE_MESHCOP_E,
} ext_comm_service_t;

typedef struct {
    bool in_use;
    bool has_meshcop;
    bool has_meshcop_e;
    char instance_name[MDNS_NAME_BUF_LEN];
    char hostname[MDNS_NAME_BUF_LEN];
    ext_comm_addr_t *addresses;
    uint16_t epskc_port;
} ext_comm_discovered_peer_t;

static ext_comm_discovered_peer_t *s_peers;
static size_t s_peer_capacity;
static bool s_meshcop_browse_started;
static bool s_meshcop_e_browse_started;

static void clear_addresses(ext_comm_addr_t **addresses)
{
    while (*addresses) {
        ext_comm_addr_t *address = *addresses;

        *addresses = address->next;
        heap_caps_free(address);
    }
}

static void reset_peer(ext_comm_discovered_peer_t *peer)
{
    clear_addresses(&peer->addresses);
    memset(peer, 0, sizeof(*peer));
}

static ext_comm_discovered_peer_t *find_peer(const char *hostname, const char *instance_name)
{
    for (size_t index = 0; index < s_peer_capacity; index++) {
        if (s_peers[index].in_use && strcmp(s_peers[index].hostname, hostname) == 0 &&
            strcmp(s_peers[index].instance_name, instance_name) == 0) {
            return &s_peers[index];
        }
    }
    return NULL;
}

static ext_comm_discovered_peer_t *find_or_add_peer(const char *hostname, const char *instance_name)
{
    ext_comm_discovered_peer_t *peer = NULL;

    for (size_t index = 0; index < s_peer_capacity; index++) {
        if (s_peers[index].in_use) {
            if (strcmp(s_peers[index].hostname, hostname) == 0 &&
                strcmp(s_peers[index].instance_name, instance_name) == 0) {
                return &s_peers[index];
            }
        } else if (!peer) {
            peer = &s_peers[index];
        }
    }
    if (!peer) {
        ext_comm_discovered_peer_t *new_peers;

        if (s_peer_capacity == EXT_COMM_DISCOVERY_MAX_PEERS) {
            return NULL;
        }
        new_peers = heap_caps_realloc(s_peers, (s_peer_capacity + 1) * sizeof(*s_peers), MALLOC_CAP_8BIT);
        if (!new_peers) {
            ESP_LOGE(EXT_COMM_DISCOVERY_TAG, "Failed to allocate External Commissioner discovery peer");
            return NULL;
        }
        s_peers = new_peers;
        peer = &s_peers[s_peer_capacity++];
    }

    memset(peer, 0, sizeof(*peer));
    peer->in_use = true;
    strlcpy(peer->hostname, hostname, sizeof(peer->hostname));
    strlcpy(peer->instance_name, instance_name, sizeof(peer->instance_name));
    return peer;
}

static void post_meshcop_event(esp_openthread_ext_comm_event_id_t event_id, const ext_comm_discovered_peer_t *peer)
{
    esp_openthread_ext_comm_event_data_t event_data = {0};
    esp_err_t err;

    event_data.epskc_port = peer->epskc_port;
    event_data.addresses = peer->addresses;
    strlcpy(event_data.instance_name, peer->instance_name, sizeof(event_data.instance_name));
    strlcpy(event_data.hostname, peer->hostname, sizeof(event_data.hostname));
    err = esp_event_post(ESP_OPENTHREAD_EXT_COMM_EVENT, event_id, &event_data, sizeof(event_data), 0);
    if (err != ESP_OK) {
        ESP_LOGW(EXT_COMM_DISCOVERY_TAG, "Failed to post MeshCoP event: %s", esp_err_to_name(err));
    }
}

static void update_peer_from_announcement(ext_comm_discovered_peer_t *peer, ext_comm_service_t service,
                                          const mdns_result_t *result)
{
    if (service == EXT_COMM_SERVICE_MESHCOP) {
        if (!peer->has_meshcop) {
            peer->has_meshcop = true;
            post_meshcop_event(ESP_OPENTHREAD_EXT_COMM_EVENT_MESHCOP_DISCOVERED, peer);
        }
        return;
    }

    bool was_active = peer->has_meshcop_e;

    peer->has_meshcop_e = true;
    if (result->port != 0) {
        peer->epskc_port = result->port;
    }
    clear_addresses(&peer->addresses);
    ext_comm_addr_t **next = &peer->addresses;
    for (const mdns_ip_addr_t *result_address = result->addr; result_address; result_address = result_address->next) {
        ext_comm_addr_t *address = heap_caps_malloc(sizeof(*address), MALLOC_CAP_8BIT);

        if (!address) {
            ESP_LOGE(EXT_COMM_DISCOVERY_TAG, "Failed to allocate External Commissioner discovery address");
            break;
        }
        esp_netif_ip_addr_copy(&address->address, &result_address->addr);
        address->next = NULL;
        *next = address;
        next = &address->next;
    }
    if (!was_active) {
        post_meshcop_event(ESP_OPENTHREAD_EXT_COMM_EVENT_MESHCOP_ACTIVE, peer);
    }
}

static void update_peer_from_expiry(ext_comm_discovered_peer_t *peer, ext_comm_service_t service)
{
    if (service == EXT_COMM_SERVICE_MESHCOP) {
        if (peer->has_meshcop) {
            post_meshcop_event(ESP_OPENTHREAD_EXT_COMM_EVENT_MESHCOP_REMOVED, peer);
            peer->has_meshcop = false;
        }
    } else if (peer->has_meshcop_e) {
        post_meshcop_event(ESP_OPENTHREAD_EXT_COMM_EVENT_MESHCOP_INACTIVE, peer);
        peer->has_meshcop_e = false;
        peer->epskc_port = 0;
        clear_addresses(&peer->addresses);
    }

    if (!peer->has_meshcop && !peer->has_meshcop_e) {
        reset_peer(peer);
    }
}

static void update_peer(const mdns_result_t *result, ext_comm_service_t service)
{
    ext_comm_discovered_peer_t *peer;

    if (!result || !result->hostname || !result->instance_name) {
        return;
    }

    peer = result->ttl ? find_or_add_peer(result->hostname, result->instance_name)
                       : find_peer(result->hostname, result->instance_name);
    if (!peer) {
        if (result->ttl) {
            ESP_LOGW(EXT_COMM_DISCOVERY_TAG, "External Commissioner discovery peer table is full");
        }
        return;
    }

    if (result->ttl == 0) {
        update_peer_from_expiry(peer, service);
    } else {
        update_peer_from_announcement(peer, service, result);
    }
}

static void meshcop_browse_notifier(mdns_result_t *result)
{
    update_peer(result, EXT_COMM_SERVICE_MESHCOP);
}

static void meshcop_e_browse_notifier(mdns_result_t *result)
{
    update_peer(result, EXT_COMM_SERVICE_MESHCOP_E);
}

static esp_err_t start_browse(const char *service, mdns_browse_notify_t notifier, bool *started)
{
    if (*started) {
        return ESP_OK;
    }

    *started = mdns_browse_new(service, MESHCOP_MDNS_PROTO, notifier) != NULL;
    if (!*started) {
        ESP_LOGE(EXT_COMM_DISCOVERY_TAG, "Failed to browse %s.%s", service, MESHCOP_MDNS_PROTO);
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t esp_openthread_ext_comm_discovery_init(void)
{
    esp_err_t err = start_browse(MESHCOP_MDNS_SERVICE, meshcop_browse_notifier, &s_meshcop_browse_started);

    if (err != ESP_OK) {
        return err;
    }
    return start_browse(MESHCOP_E_MDNS_SERVICE, meshcop_e_browse_notifier, &s_meshcop_e_browse_started);
}
