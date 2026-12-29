#include "web.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_http_server.h"
#include "lights.h"
#include "motors.h"
#include "sound.h"

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");

static esp_err_t index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start);
}

/* Text protocol, phone to tank:
 *   "m <left> <right>"  track power, -100..100
 *   "l <0|1>"           lights
 *   "s <0|1>"           sound
 *   "p"                 ping
 * Everything except "m" is answered with "<lights> <sound>", so each connected
 * phone shows the real state and can tell that the link is alive. */
static esp_err_t ws_handler(httpd_req_t *req)
{
    if (req->method == HTTP_GET) {
        return ESP_OK; /* handshake finished */
    }

    char msg[32] = {0};
    httpd_ws_frame_t frame = {.payload = (uint8_t *)msg};
    /* Longer frames are rejected, which closes the connection */
    ESP_RETURN_ON_ERROR(httpd_ws_recv_frame(req, &frame, sizeof(msg) - 1), "web", "bad frame");
    if (frame.type != HTTPD_WS_TYPE_TEXT) {
        return ESP_OK;
    }

    int a, b;
    if (sscanf(msg, "m %d %d", &a, &b) == 2) {
        motors_set(a, b);
        return ESP_OK;
    }
    if (sscanf(msg, "l %d", &a) == 1) {
        lights_set(a != 0);
    } else if (sscanf(msg, "s %d", &a) == 1) {
        sound_set(a != 0);
    }

    char reply[8];
    snprintf(reply, sizeof(reply), "%d %d", lights_get(), sound_get());
    httpd_ws_frame_t out = {
        .type = HTTPD_WS_TYPE_TEXT,
        .payload = (uint8_t *)reply,
        .len = strlen(reply),
    };
    return httpd_ws_send_frame(req, &out);
}

void web_start(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.lru_purge_enable = true; /* phones that walked away must not use up all sockets */

    httpd_handle_t server;
    ESP_ERROR_CHECK(httpd_start(&server, &cfg));

    const httpd_uri_t index = {.uri = "/", .method = HTTP_GET, .handler = index_handler};
    const httpd_uri_t ws = {.uri = "/ws", .method = HTTP_GET, .handler = ws_handler, .is_websocket = true};
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &index));
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &ws));
}
