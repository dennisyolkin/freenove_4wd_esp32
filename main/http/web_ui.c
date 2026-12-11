#include "http/web_ui.h"

#include <stdint.h>

/*
 * The build embeds web/dist/index.html.gz into flash (see target_add_binary_data in
 * CMakeLists.txt). The linker exposes its bounds as these symbols; the names are derived
 * from the file name. The data is read straight from flash — no RAM copy is made.
 */
extern const uint8_t index_html_gz_start[] asm("_binary_index_html_gz_start");
extern const uint8_t index_html_gz_end[] asm("_binary_index_html_gz_end");

static esp_err_t handle_index(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    /* Bytes are already gzip-compressed; the browser decompresses them transparently. */
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    /* Always revalidate, so a freshly flashed UI shows up without a hard refresh. */
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");

    return httpd_resp_send(req, (const char *)index_html_gz_start,
                           index_html_gz_end - index_html_gz_start);
}

esp_err_t web_ui_register(httpd_handle_t server)
{
    static const httpd_uri_t route = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = handle_index,
    };
    return httpd_register_uri_handler(server, &route);
}
