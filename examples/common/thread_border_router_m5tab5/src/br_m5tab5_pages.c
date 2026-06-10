/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_pages.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_layout.h"
#include "br_m5tab5_net_status.h"
#include "br_m5tab5_screen_dimming.h"
#include "br_m5tab5_theme.h"

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* One overlay page is shown at a time; the detail sub-page (Devices) stacks on top of it. */
static lv_obj_t *s_page = NULL;
static lv_obj_t *s_detail = NULL;
static uint8_t *s_topo_buf = NULL; /* topology canvas buffer (freed when the page closes) */

static void close_page(void)
{
    if (s_detail) {
        br_m5tab5_delete_page(s_detail);
        s_detail = NULL;
    }
    if (s_page) {
        br_m5tab5_delete_page(s_page);
        s_page = NULL;
    }
    if (s_topo_buf) {
        heap_caps_free(s_topo_buf);
        s_topo_buf = NULL;
    }
}

static void back_to_home_cb(lv_event_t *e)
{
    (void)e;
    close_page();
    br_m5tab5_show_main_page();
}

/* A surface card with a left-aligned accent title and tight rows. */
static lv_obj_t *card_titled(lv_obj_t *content, const char *title)
{
    lv_obj_t *card = br_m5tab5_card(content, 96);
    if (!card) {
        return NULL;
    }
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(card, 4, LV_PART_MAIN);
    if (title) {
        lv_obj_t *t = lv_label_create(card);
        lv_label_set_text(t, title);
        lv_obj_set_style_text_color(t, BR_THEME_ACCENT, LV_PART_MAIN);
        lv_obj_set_style_text_font(t, &lv_font_montserrat_24, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(t, 6, LV_PART_MAIN);
    }
    return card;
}

static void kv(lv_obj_t *card, const char *k, const char *v)
{
    br_m5tab5_kv_row(card, k, (v && v[0]) ? v : "--");
}

/* ─────────────────────────── Connectivity ─────────────────────────── */
void br_m5tab5_network_show(void)
{
    bsp_display_lock(portMAX_DELAY);
    lv_obj_t *content = NULL;
    s_page = br_m5tab5_page("Connectivity", back_to_home_cb, &content);
    if (!s_page) {
        bsp_display_unlock();
        return;
    }
    br_backbone_t bb;
    br_m5tab5_net_status_get_backbone(&bb);
    char buf[48];

    lv_obj_t *c = card_titled(content, "Wi-Fi backbone");
    kv(c, "Status", bb.wifi_connected ? "Connected" : "Offline");
    kv(c, "SSID", bb.ssid);
    snprintf(buf, sizeof(buf), "%d dBm", bb.rssi);
    kv(c, "Signal", bb.rssi ? buf : "--");
    kv(c, "MAC", bb.mac);

    c = card_titled(content, "IPv4 (infrastructure)");
    kv(c, "Address", bb.ipv4);
    kv(c, "Gateway", bb.gateway);
    kv(c, "Netmask", bb.netmask);

    c = card_titled(content, "IPv6 routing");
    kv(c, "Mesh-local", bb.mesh_local_addr);
    kv(c, "OMR prefix", bb.omr_addr);

    br_m5tab5_display_page(s_page);
    bsp_display_unlock();
}

/* ─────────────────────────── Credentials ─────────────────────────── */
static br_dataset_t s_ds;
static lv_obj_t *s_key_lbl = NULL;
static lv_obj_t *s_pskc_lbl = NULL;
static bool s_revealed = false;

static void mask_into(char *dst, size_t dn, const char *src)
{
    size_t n = strlen(src);
    if (n > dn - 1) {
        n = dn - 1;
    }
    memset(dst, '*', n);
    dst[n] = '\0';
}

static void apply_reveal(void)
{
    char m[40];
    if (s_key_lbl) {
        if (s_revealed) {
            lv_label_set_text(s_key_lbl, s_ds.network_key);
        } else {
            mask_into(m, sizeof(m), s_ds.network_key);
            lv_label_set_text(s_key_lbl, m);
        }
    }
    if (s_pskc_lbl) {
        if (s_revealed) {
            lv_label_set_text(s_pskc_lbl, s_ds.pskc);
        } else {
            mask_into(m, sizeof(m), s_ds.pskc);
            lv_label_set_text(s_pskc_lbl, m);
        }
    }
}

static void reveal_cb(lv_event_t *e)
{
    (void)e;
    s_revealed = !s_revealed;
    apply_reveal();
}

void br_m5tab5_credentials_show(void)
{
    bsp_display_lock(portMAX_DELAY);
    lv_obj_t *content = NULL;
    s_page = br_m5tab5_page("Credentials", back_to_home_cb, &content);
    if (!s_page) {
        bsp_display_unlock();
        return;
    }
    br_m5tab5_net_status_get_dataset(&s_ds);
    s_revealed = false;
    s_key_lbl = s_pskc_lbl = NULL;
    char buf[32];

    lv_obj_t *c = card_titled(content, "Active operational dataset");
    kv(c, "Network name", s_ds.network_name);
    snprintf(buf, sizeof(buf), "0x%04X", s_ds.panid);
    kv(c, "PAN ID", buf);
    kv(c, "Extended PAN ID", s_ds.ext_panid);
    snprintf(buf, sizeof(buf), "%u", s_ds.channel);
    kv(c, "Channel", buf);
    kv(c, "Mesh-local prefix", s_ds.mesh_local_prefix);
    kv(c, "OMR prefix", s_ds.omr_prefix);
    snprintf(buf, sizeof(buf), "0x%08lX", (unsigned long)s_ds.partition_id);
    kv(c, "Partition", buf);
    snprintf(buf, sizeof(buf), "Thread 1.%d", s_ds.thread_version >= 4 ? s_ds.thread_version - 1 : 1);
    kv(c, "Version", buf);

    c = card_titled(content, "Secrets");
    s_key_lbl = br_m5tab5_kv_row(c, "Network key", "");
    s_pskc_lbl = br_m5tab5_kv_row(c, "PSKc", "");
    apply_reveal();
    br_m5tab5_theme_button(c, s_revealed ? "Hide keys" : "Reveal keys", BR_BTN_SECONDARY, reveal_cb, NULL);

    c = card_titled(content, NULL);
    lv_obj_t *warn = lv_label_create(c);
    lv_label_set_text(warn,
                      LV_SYMBOL_WARNING
                      "  Anyone with the network key and PAN ID can join this mesh. Never share these by screenshot.");
    lv_obj_set_style_text_color(warn, BR_THEME_AMBER, LV_PART_MAIN);
    lv_obj_set_style_text_font(warn, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_width(warn, LV_PCT(100));
    lv_label_set_long_mode(warn, LV_LABEL_LONG_WRAP);

    br_m5tab5_display_page(s_page);
    bsp_display_unlock();
}

/* ─────────────────────────── Devices ─────────────────────────── */
static br_net_snapshot_t s_dev_snap;

static const char *role_name(br_role_t r)
{
    switch (r) {
    case BR_ROLE_LEADER:
        return "Leader / Border Router";
    case BR_ROLE_ROUTER:
        return "Router";
    case BR_ROLE_CHILD_MED:
        return "Minimal end device";
    case BR_ROLE_CHILD_SED:
        return "Sleepy end device";
    default:
        return "Offline";
    }
}

static void fmt_age(char *dst, size_t dn, uint32_t age_s)
{
    if (age_s < 60) {
        snprintf(dst, dn, "%lus", (unsigned long)age_s);
    } else if (age_s < 3600) {
        snprintf(dst, dn, "%lum", (unsigned long)(age_s / 60));
    } else {
        snprintf(dst, dn, "%luh", (unsigned long)(age_s / 3600));
    }
}

static void device_detail_back_cb(lv_event_t *e)
{
    (void)e;
    if (s_detail) {
        br_m5tab5_delete_page(s_detail);
        s_detail = NULL;
    }
}

static void device_row_cb(lv_event_t *e)
{
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= s_dev_snap.neighbor_count) {
        return;
    }
    const br_neighbor_t *nb = &s_dev_snap.neighbors[idx];
    char buf[48];

    lv_obj_t *content = NULL;
    s_detail = br_m5tab5_page("Device", device_detail_back_cb, &content);
    if (!s_detail) {
        return;
    }
    lv_obj_t *c = card_titled(content, role_name(nb->role));
    snprintf(buf, sizeof(buf), "0x%04X", nb->rloc16);
    kv(c, "RLOC16", buf);
    kv(c, "Extended addr", nb->ext_addr);
    snprintf(buf, sizeof(buf), "%d / 3", nb->lqi);
    kv(c, "Link quality", buf);
    snprintf(buf, sizeof(buf), "%d dBm", nb->rssi);
    kv(c, "RSSI", buf);
    kv(c, "Rx-on-when-idle", nb->rx_on ? "yes" : "no (sleepy)");
    fmt_age(buf, sizeof(buf), nb->age_s);
    kv(c, "Last heard", buf);

    br_m5tab5_display_page(s_detail);
}

/* A tappable device list row: name/rloc + role badge | signal + age. */
static void device_row(lv_obj_t *parent, int idx, const br_neighbor_t *nb)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_width(row, LV_PCT(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(row, BR_THEME_SURFACE, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row, BR_THEME_RAISED, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(row, 12, LV_PART_MAIN);
    lv_obj_set_style_border_width(row, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(row, 14, LV_PART_MAIN);
    lv_obj_set_style_pad_ver(row, 12, LV_PART_MAIN);
    lv_obj_set_style_pad_column(row, 10, LV_PART_MAIN);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(row, device_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
    add_touch_event_handler(row);

    br_m5tab5_role_badge(row, nb->role);

    lv_obj_t *name = lv_label_create(row);
    char buf[24];
    snprintf(buf, sizeof(buf), "0x%04X", nb->rloc16);
    lv_label_set_text(name, buf);
    lv_obj_set_style_text_color(name, BR_THEME_TEXT, LV_PART_MAIN);
    lv_obj_set_style_text_font(name, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_flex_grow(name, 1);

    char age[12];
    fmt_age(age, sizeof(age), nb->age_s);
    lv_obj_t *al = lv_label_create(row);
    lv_label_set_text(al, age);
    lv_obj_set_style_text_color(al, BR_THEME_TEXT_DIM, LV_PART_MAIN);
    lv_obj_set_style_text_font(al, &lv_font_montserrat_20, LV_PART_MAIN);

    br_m5tab5_signal_bars(row, nb->lqi, true);
}

void br_m5tab5_devices_show(void)
{
    bsp_display_lock(portMAX_DELAY);
    lv_obj_t *content = NULL;
    s_page = br_m5tab5_page("Devices", back_to_home_cb, &content);
    if (!s_page) {
        bsp_display_unlock();
        return;
    }
    br_m5tab5_net_status_get(&s_dev_snap);

    lv_obj_t *c = card_titled(content, "This border router");
    char buf[40];
    snprintf(buf, sizeof(buf), "0x%04X", s_dev_snap.rloc16);
    kv(c, "RLOC16", buf);
    kv(c, "Role", s_dev_snap.role[0] ? s_dev_snap.role : "--");

    snprintf(buf, sizeof(buf), "Directly reachable (%d)", s_dev_snap.neighbor_count);
    br_m5tab5_section_label(content, buf);

    if (s_dev_snap.neighbor_count == 0) {
        lv_obj_t *empty = card_titled(content, NULL);
        lv_obj_t *l = lv_label_create(empty);
        lv_label_set_text(l, "No devices yet. Tap Add device on the home screen to commission one.");
        lv_obj_set_style_text_color(l, BR_THEME_TEXT_DIM, LV_PART_MAIN);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_20, LV_PART_MAIN);
        lv_obj_set_width(l, LV_PCT(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    } else {
        for (int i = 0; i < s_dev_snap.neighbor_count; i++) {
            device_row(content, i, &s_dev_snap.neighbors[i]);
        }
    }

    br_m5tab5_display_page(s_page);
    bsp_display_unlock();
}

/* ─────────────────────────── Diagnostics ─────────────────────────── */
void br_m5tab5_diagnostics_show(void)
{
    bsp_display_lock(portMAX_DELAY);
    lv_obj_t *content = NULL;
    s_page = br_m5tab5_page("Diagnostics", back_to_home_cb, &content);
    if (!s_page) {
        bsp_display_unlock();
        return;
    }
    br_net_snapshot_t snap;
    br_m5tab5_net_status_get(&snap);
    char buf[48];

    lv_obj_t *c = card_titled(content, "Radio");
    snprintf(buf, sizeof(buf), "%u", snap.channel);
    kv(c, "Channel", buf);
    snprintf(buf, sizeof(buf), "%d dBm", snap.wifi_rssi);
    kv(c, "Wi-Fi RSSI", snap.wifi_rssi ? buf : "--");
    kv(c, "Thread role", snap.role[0] ? snap.role : "--");

    c = card_titled(content, "Mesh");
    snprintf(buf, sizeof(buf), "%d", snap.neighbor_count);
    kv(c, "Neighbors", buf);
    snprintf(buf, sizeof(buf), "%d", snap.router_count);
    kv(c, "Adjacent routers", buf);
    snprintf(buf, sizeof(buf), "0x%04X", snap.panid);
    kv(c, "PAN ID", buf);

    c = card_titled(content, "Uptime");
    uint32_t u = snap.uptime_s;
    snprintf(buf, sizeof(buf), "%lud %02lu:%02lu:%02lu", (unsigned long)(u / 86400),
             (unsigned long)((u % 86400) / 3600), (unsigned long)((u % 3600) / 60), (unsigned long)(u % 60));
    kv(c, "Since boot", buf);

    lv_obj_t *note = lv_label_create(content);
    lv_label_set_text(note, "Live OpenThread log streaming is on the roadmap.");
    lv_obj_set_style_text_color(note, BR_THEME_TEXT_DIM, LV_PART_MAIN);
    lv_obj_set_style_text_font(note, &lv_font_montserrat_20, LV_PART_MAIN);

    br_m5tab5_display_page(s_page);
    bsp_display_unlock();
}

/* ─────────────────────────── Topology ───────────────────────────
 * A structured tree drawn on a fixed, centered canvas (rotation-safe: 680x520 fits inside the 720 short
 * edge in either orientation). The BR/Leader sits at the top; its directly-reachable neighbors fan out
 * below, link-coloured by role. (Full multi-hop topology -- a router's own children -- needs network-
 * diagnostic CoAP queries and is on the roadmap; this shows what the BR sees directly.) */
#define TOPO_W 680
#define TOPO_H 520

static void topo_circle(lv_layer_t *layer, int x, int y, int r, lv_color_t col)
{
    lv_draw_rect_dsc_t rd;
    lv_draw_rect_dsc_init(&rd);
    rd.bg_color = col;
    rd.bg_opa = LV_OPA_COVER;
    rd.radius = LV_RADIUS_CIRCLE;
    lv_area_t a = {x - r, y - r, x + r, y + r};
    lv_draw_rect(layer, &rd, &a);
}

static void topo_link(lv_layer_t *layer, int x1, int y1, int x2, int y2, lv_color_t col)
{
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = col;
    ld.width = 3;
    ld.opa = 110;
    ld.round_start = ld.round_end = 1;
    ld.p1.x = x1;
    ld.p1.y = y1;
    ld.p2.x = x2;
    ld.p2.y = y2;
    lv_draw_line(layer, &ld);
}

static void topo_label(lv_layer_t *layer, int cx, int y, const char *txt, lv_color_t col)
{
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.text = txt;
    dsc.color = col;
    dsc.font = &lv_font_montserrat_20;
    dsc.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t a = {cx - 80, y, cx + 80, y + 24};
    lv_draw_label(layer, &dsc, &a);
}

static void topo_node_xy(int i, int n, int *x, int *y)
{
    const int margin = 80, per_row = 5;
    int row = i / per_row, col = i % per_row;
    int rem = n - row * per_row;
    int in_row = (rem < per_row) ? rem : per_row;
    *x = margin + (int)((col + 0.5f) * (TOPO_W - 2 * margin) / in_row);
    *y = 250 + row * 180;
}

static void topo_draw(lv_obj_t *canvas, const br_net_snapshot_t *snap)
{
    lv_canvas_fill_bg(canvas, BR_THEME_BG, LV_OPA_COVER);
    lv_layer_t layer;
    lv_canvas_init_layer(canvas, &layer);

    const int cx = TOPO_W / 2, br_y = 72;
    int n = snap->neighbor_count;
    if (n > 10) {
        n = 10;
    }

    /* links first so the nodes sit on top */
    for (int i = 0; i < n; i++) {
        int x, y;
        topo_node_xy(i, n, &x, &y);
        topo_link(&layer, cx, br_y + 28, x, y - 18, br_m5tab5_role_color(snap->neighbors[i].role));
    }
    /* this border router */
    topo_circle(&layer, cx, br_y, 28, BR_THEME_ACCENT);
    topo_label(&layer, cx, br_y + 36, "Border Router", BR_THEME_TEXT);
    /* neighbors */
    for (int i = 0; i < n; i++) {
        int x, y;
        topo_node_xy(i, n, &x, &y);
        topo_circle(&layer, x, y, 18, br_m5tab5_role_color(snap->neighbors[i].role));
        char rl[10];
        snprintf(rl, sizeof(rl), "%04X", snap->neighbors[i].rloc16);
        topo_label(&layer, x, y + 22, rl, BR_THEME_TEXT_DIM);
    }
    lv_canvas_finish_layer(canvas, &layer);
}

static void legend_item(lv_obj_t *row, br_role_t role, const char *txt)
{
    lv_obj_t *item = lv_obj_create(row);
    lv_obj_remove_style_all(item);
    lv_obj_set_size(item, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(item, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(item, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(item, 6, LV_PART_MAIN);
    lv_obj_clear_flag(item, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *dot = lv_obj_create(item);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, 12, 12);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(dot, br_m5tab5_role_color(role), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, LV_PART_MAIN);

    lv_obj_t *l = lv_label_create(item);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, BR_THEME_TEXT_DIM, LV_PART_MAIN);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_20, LV_PART_MAIN);
}

void br_m5tab5_topology_show(void)
{
    bsp_display_lock(portMAX_DELAY);
    lv_obj_t *content = NULL;
    s_page = br_m5tab5_page("Mesh Topology", back_to_home_cb, &content);
    if (!s_page) {
        bsp_display_unlock();
        return;
    }
    br_net_snapshot_t snap;
    br_m5tab5_net_status_get(&snap);

    s_topo_buf = heap_caps_malloc(TOPO_W * TOPO_H * 2, MALLOC_CAP_SPIRAM);
    if (s_topo_buf) {
        lv_obj_t *canvas = lv_canvas_create(content);
        if (canvas) {
            lv_canvas_set_buffer(canvas, s_topo_buf, TOPO_W, TOPO_H, LV_COLOR_FORMAT_RGB565);
            topo_draw(canvas, &snap);
            add_touch_event_handler(canvas);
        }
    }

    if (snap.neighbor_count == 0) {
        lv_obj_t *l = lv_label_create(content);
        lv_label_set_text(l, "No devices connected yet.");
        lv_obj_set_style_text_color(l, BR_THEME_TEXT_DIM, LV_PART_MAIN);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_20, LV_PART_MAIN);
    }

    /* legend */
    lv_obj_t *legend = lv_obj_create(content);
    lv_obj_remove_style_all(legend);
    lv_obj_set_width(legend, LV_PCT(96));
    lv_obj_set_height(legend, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(legend, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(legend, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(legend, LV_OBJ_FLAG_SCROLLABLE);
    legend_item(legend, BR_ROLE_LEADER, "BR");
    legend_item(legend, BR_ROLE_ROUTER, "Router");
    legend_item(legend, BR_ROLE_CHILD_MED, "End dev");
    legend_item(legend, BR_ROLE_CHILD_SED, "Sleepy");

    br_m5tab5_display_page(s_page);
    bsp_display_unlock();
}
