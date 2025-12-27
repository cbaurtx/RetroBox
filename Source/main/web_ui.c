/**
 * @file web_ui.c
 * @version 0.1
 * @author Cbaurtx
 * @date 07.05.2025
 * @copyright cbaurtx
 * @brief Module with Retrobox web interface
 * @license MIT license
 * @details
 * Module with Retrobox web interface, There are three web pages zo
 * setuo internet streaming stations, to upload the station annoucements
 * and setting up the codes of the IR remote control
 */
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "esp_vfs.h" // For file system definitions
#include "sdkconfig.h"
#include <ctype.h>
#include <stdio.h>

#include <dirent.h>
#include <string.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <sys/unistd.h>

#include "audio.h"
#include "ir.h"
#include "stations.h"
#include "web_icons.h"
#include "http_helpers.h"

#define MAX_NUM_IR_CODES 33

#define MAX_FILE_SIZE (200 * 1024)
#define MAX_FILE_SIZE_STR "200KB"
#define BUFSIZE 8192

FILE* web_ir_codes_file;

#define IS_FILE_EXT(filename, ext)                                                                 \
    (strcasecmp(&filename[strlen(filename) - sizeof(ext) + 1], ext) == 0)

/* Max length a file path can have on storage */
#define FILE_PATH_MAX (ESP_VFS_PATH_MAX + CONFIG_SPIFFS_OBJ_NAME_LEN)
/* Scratch buffer size */
#define SCRATCH_BUFSIZE 8192

static const char* TAG = "web_ui";

struct file_server_data
{
    /* Base path of file storage */
    char base_path[ESP_VFS_PATH_MAX + 1];

    /* Scratch buffer for temporary storage during file transfer */
    char scratch[SCRATCH_BUFSIZE];
} __attribute__((section(".dram1")));

static char buf[BUFSIZE] __attribute__((section(".dram1"))); // use PSRAM

#include <ctype.h>
#include <stdio.h>

// Handler for serving the SVGZ background image
esp_err_t svgz_get_handler(httpd_req_t* req)
{
    ESP_LOGI(TAG, "Serve SVGZ background image");
    FILE* file = fopen("/spiffs/RetroBox.svgz", "r");
    if (!file)
    {
        ESP_LOGE(TAG, "Cannot find SVGZ file");
        httpd_resp_send_404(req);
        return ESP_FAIL;
    }
    size_t read_bytes;
    httpd_resp_set_type(req, "image/svg+xml");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");

    while ((read_bytes = fread(buf, 1, sizeof(buf), file)) > 0)
    {
        httpd_resp_send_chunk(req, buf, read_bytes);
    }
    fclose(file);
    httpd_resp_send_chunk(req, NULL, 0); // End response
    return ESP_OK;
}

/** GET handler serving embedded icon,
 * refer to COMPONENT_EMBED_FILES "favicon.ico" in file CMakeLists.txt */
esp_err_t favicon_get_handler(httpd_req_t* req)
{
    extern const unsigned char favicon_ico_start[] asm("_binary_favicon_ico_start");
    extern const unsigned char favicon_ico_end[] asm("_binary_favicon_ico_end");
    const size_t               favicon_ico_size = (favicon_ico_end - favicon_ico_start);

    ESP_LOGI(TAG, "serve icon");
    httpd_resp_set_type(req, "image/x-icon");
    httpd_resp_send(req, (const char*) favicon_ico_start, favicon_ico_size);
    return ESP_OK;
}

/* Handler to redirect incoming GET request for /ircodes.html to /
 * This can be overridden by uploading file with same name */
static esp_err_t html_ir_codes_handler(httpd_req_t* req)
{
    uint32_t ir_address  = 0x00;
    int      count_codes = 0;
    uint16_t ir_code;

    ESP_LOGI(TAG, "IR codes handler");

    /* Send HTML file header */
    httpd_resp_sendstr_chunk(req, "<!DOCTYPE html>"
                                  "<html lang=\"en\">\n"
                                  "<head>\n"
                                  "<meta charset=\"UTF-8\">\n"
                                  "<meta name=\"viewport\" content=\"width=device-width, "
                                  "initial-scale=1.0\">\n"
                                  "<title>Retro Box IR Remote Codes</title>\n"
                                  "<style>"
                                  "body {"
                                  "  background-image: url('/RetroBox.svgz');"
                                  "  background-size: cover;"
                                  "  background-repeat: no-repeat;"
                                  "  background-position: center top;"
                                  "  overflow: scroll;"
                                  "  min-height: 200vh;"
                                  "  margin: 0 0;"
                                  "  font-family: Arial, sans-serif;"
                                  "}"
                                  ".ircode-table {"
                                  "  border: 2px solid #840000;"
                                  "  border-collapse: collapse;"
                                  "  width: 90%;"
                                  "  margin-left: 35px;"
                                  "}"
                                  ".ircoodes-table th, .ircodes-table td {"
                                  "  border: 2px solid #840000;"
                                  "  color: #840000;"
                                  "  padding-left: 10px;"
                                  "  padding-right: 10px;"
                                  "}"
                                  "  .content {padding-top: 120vh; margin-left: 20vh;}"
                                  "</style>"
                                  "</head><body>" // End header; begin HTML body
                                  "<div class=\"content\">");

    web_ir_codes_file = fopen(IR_CODES_FILE_NAME, "rb");
    if (web_ir_codes_file == NULL)
    {
        ESP_LOGE(TAG, "Could not open IR codes file %s", IR_CODES_FILE_NAME);
        return ESP_FAIL;
    };
    if (fread(&ir_address, sizeof(ir_address), 1, web_ir_codes_file) <= 0)
    {
        ESP_LOGE(TAG, "IR codes file read error");
        fclose(web_ir_codes_file);
        return ESP_FAIL;
    };

    httpd_resp_sendstr_chunk(
        req, "<form action=\"/submit\" style=\"display: inline;\" method=\"POST\">");

    sprintf( // Input field for IR remote address
        buf,
        "<style>\n.indented {\nmargin-left: 50px;}\n</style>"
        "Address:"
        "<input type=\"text\" name=\"01ir_address\" value=\"%08X\" size=\"8\""
        "style=\"border: none;\"/>",
        (int) ir_address);
    httpd_resp_sendstr_chunk(req, buf);

    httpd_resp_sendstr_chunk(
        req, // Button Submit
        "&nbsp;<button id\"submit_ir\" type=\"submit\" name=\"02submit_button\" "
        "value=\"2\">"
        "Submit Form</button>");

    httpd_resp_sendstr_chunk(req, // Button Setup stations
                             "<button id\"stations\" type=\"button\""
                             " onclick=\"location.href=\'/index.html';\" value=\""
                             "Go to \"\">Setup Stations</button>");

    httpd_resp_sendstr_chunk(req, // Button Setup announcements
                             "<button id\"annoucements\" type=\"button\""
                             " onclick=\"location.href=\'/';\" value=\""
                             "Go to \"\">Setup Announcements</button>");

    // send table with IR remote codes.
    // table header

    httpd_resp_sendstr_chunk(req, "<table class=\"ir-table\" border=\"1\">"
                                  "<col width=\"80px\" /><col width=\"30px\" />"
                                  "<col width=\"80px\" /><col width=\"30px\" />"
                                  "<col width=\"80px\" /><col width=\"30px\" />"
                                  "<thead><tr><th>Key</th><th>Code</th><th>Key</th>"
                                  "<th>Code</th><th>Key</th><th>Code</th><th>Key</th>"
                                  "<th>Code</th></tr></thead>"
                                  "<tbody>");

    /* Table rows */

    ESP_LOGI(TAG, "Num ir codes: %d", ir_evt_codes_len);

    while ((fread(&ir_code, sizeof(ir_code), 1, web_ir_codes_file) > 0) &&
           (count_codes < ir_evt_codes_len))
    {

        ESP_LOGI(TAG, "Count: %d, ir: %x, code: %x", count_codes, ir_code,
                 ir_evt_codes[count_codes]);
        if ((count_codes % 0x04) == 0)
            httpd_resp_sendstr_chunk(req, "<tr>");

        sprintf(buf,
                "<td>%s</td><td><input type=\"text\" name=\"%02dir_code\" "
                "value=\"%04X\" "
                "style=\"border: none;\"/></td>",
                ir_key_table[count_codes].icon, count_codes, ir_code);
        httpd_resp_sendstr_chunk(req, buf);
        count_codes++;
        if ((count_codes % 0x04) == 0)
            httpd_resp_sendstr_chunk(req, "</tr>");
    }
    ESP_LOGI(TAG, "Done HTML rows");

    if ((count_codes % 0x04) != 0)
        httpd_resp_sendstr_chunk(req, "</tr>");

    httpd_resp_sendstr_chunk(req, "</tbody></table>");

    fclose(web_ir_codes_file);

    /* Send remaining chunk of HTML file to complete it */
    httpd_resp_sendstr_chunk(req, "</form></div></body></html>");

    /* Send empty chunk to signal HTTP response completion */
    httpd_resp_sendstr_chunk(req, NULL);

    return ESP_OK;
};

/* Handler to redirect incoming GET request for /index.html to /
 * This can be overridden by uploading file with same name */
static esp_err_t index_html_get_handler(httpd_req_t* req)
{
    static stream_t station __attribute__((section(".dram1"))); // Place in PSRAM
    int             toggle_stat = 0;
    int             count_tbl   = 0;
    int             count_sel   = 0;

    uint8_t default_channel;
    uint8_t default_volume;

    get_default_channel(&default_channel);
    ESP_LOGI(TAG, "Default channel web: %d", default_channel + 1);

    get_default_volume(&default_volume);
    ESP_LOGI(TAG, "Default volume web: %d", default_volume);

    if (scan_get_start() == ESP_OK)
    {
        ESP_LOGI(TAG, "Opened station file");
    };

    ESP_LOGI(TAG, "index_html_get_handler");
    /* Send HTML file header */
    httpd_resp_sendstr_chunk(
        req,
        "<!DOCTYPE html>"
        "<html lang=\"en\">\n"
        "<head>\n"
        "<meta charset=\"UTF-8\">\n"
        "<meta name=\"viewport\" content=\"width=device-width, "
        "initial-scale=1.0\">\n"
        "<title>Retro Box Stations</title>\n"
        "<style>"
        "body {"
        "  background-image: url('/RetroBox.svgz');"
        "  background-size: cover;"
        "  background-repeat: no-repeat;"
        "  background-position: center top;"
        "  overflow: scroll;"
        "  min-height: 200vh;"
        "  margin: 0 0;"
        "  font-family: Arial, sans-serif;"
        "}"
        ".station-table {"
        "  border: 2px solid #840000;"
        "  border-collapse: collapse;"
        "  width: 90%;"
        "}"
        ".dir-table th, .dir-table td {"
        "  border: 2px solid #840000;"
        "  color: #840000;"
        "  padding-left: 10px;"
        "  padding-right: 10px;"
        "}"
        ".content {padding-top: 120vh; margin-left: 20vh;}"
        "</style>"
        "</head><body>" // End header; begin HTML body
        "<div class=\"content\">"
        "<form action=\"/submit\" style=\"display: inline;\" method=\"POST\">");

    sprintf( // Input field for default channel
        buf,
        "Channel:"
        "<input type=\"text\" name=\"01default_channel\" value=\"%d\" size=\"1\""
        "style=\"border: none;\"/>",
        default_channel + 1);
    httpd_resp_sendstr_chunk(req, buf);

    sprintf( // Input field for default volume
        buf,
        "Volume:"
        "<input type=\"text\" name=\"01default_volume\" value=\"%d\" size=\"1\""
        "style=\"border: none;\"/>",
        default_volume);
    httpd_resp_sendstr_chunk(req, buf);

    httpd_resp_sendstr_chunk(req, // Button Submit
                             "&nbsp;<button id\"submit\" type=\"submit\" name=\"01submit_button\" "
                             "value=\"1\">"
                             "Submit Form</button>");

    httpd_resp_sendstr_chunk(req, // Button Setup IR codes
                             "<button id\"ircodes\" type=\"button\""
                             " onclick=\"location.href=\'/ircodes.html';\" value=\""
                             "Go to \"\">Setup IR Codes</button>");

    httpd_resp_sendstr_chunk(req, // Button Setup announcements
                             "<button id\"annoucements\" type=\"button\""
                             " onclick=\"location.href=\'/';\" value=\""
                             "Go to \"\">Setup Announcements</button>"
                             "</div>");

    /* Table head */
    httpd_resp_sendstr_chunk(req, "<table class=\"station-table\" border=\"1\">"
                                  "<col width=\"10px\" />"
                                  "<col width=\"300px\" /><col width=\"400px\" />"
                                  "<col width=\"30px\" /><col width=\"50px\" />"
                                  "<col width=\"10px\" />"
                                  "<col width=\"300px\" /><col width=\"400px\" />"
                                  "<col width=\"30px\" /><col width=\"50px\" />"
                                  "<thead><tr><th>Ch</th><th>Name</th><th>Address</th>"
                                  "<th>Type</th><th>Playlist</th><th>Ch</th>"
                                  "<th>Name</th><th>Address</th>"
                                  "<th>Type</th><th>Playlist</th>"
                                  "</tr></thead>"
                                  "<tbody>");

    // Table rows
    while (get_next_station(&station) == ESP_OK)
    {
        toggle_stat ^= 1;
        ESP_LOGI(TAG, "Read from stations_file:\n%s", station.name);
        if (toggle_stat)
            httpd_resp_sendstr_chunk(req, "<tr>");

        sprintf(buf,
                "<td>%2d</td><td><input type=\"text\" name=\"%02dname\" value=\"%s\" "
                "style=\"border: none;\"/>",
                count_tbl + 1, count_tbl, station.name);
        httpd_resp_sendstr_chunk(req, buf);
        sprintf(buf,
                "<td><input type=\"text\" name=\"%02duri\" value=\"%s\" "
                "style=\"border: none;\"//>",
                count_tbl, station.uri[0]);
        httpd_resp_sendstr_chunk(req, buf);
        if (station.link_pattern >= aac)
        { // none and spif are not OK, here
            sprintf(buf, "<td><select name=\"%02dtype\">", count_tbl);
            httpd_resp_sendstr_chunk(req, buf);
            for (count_sel = 0;
                 count_sel < (sizeof(link_pattern_select) / sizeof(link_pattern_select)[0]);
                 count_sel++)
            {
                sprintf(buf, "<option value=\"%d\" %s>%s</option>", count_sel,
                        (count_sel == (station.link_pattern - 2)) ? "selected" : "",
                        link_pattern_select[count_sel]);
                ESP_LOGI(TAG, "Select string: %s", buf);
                httpd_resp_sendstr_chunk(req, buf);
            };
            sprintf(buf, "</select></td>");
            httpd_resp_sendstr_chunk(req, buf);
        }
        else
        {
            sprintf(buf, "<td></td>");
            httpd_resp_sendstr_chunk(req, buf);
        };

        sprintf(buf,
                "<td><input type=\"checkbox\" name=\"%02displ\" %s />"
                "</td>",
                count_tbl, station.via_playlist ? "checked" : "");
        httpd_resp_sendstr_chunk(req, buf);
        count_tbl++;
        if (!toggle_stat)
            httpd_resp_sendstr_chunk(req, "</tr>\n");
    };

    if (scan_get_finish() == ESP_OK)
    {
        ESP_LOGI(TAG, "Closed station file");
    };

    /* Finish the file list table */
    httpd_resp_sendstr_chunk(req, "</tbody></table>");

    /* Send remaining chunk of HTML file to complete it */
    httpd_resp_sendstr_chunk(req, "</form></div></body></html>");

    /* Send empty chunk to signal HTTP response completion */
    httpd_resp_sendstr_chunk(req, NULL);

    // httpd_resp_set_status(req, "307 Temporary Redirect");
    // httpd_resp_set_hdr(req, "Location", "/");
    // httpd_resp_send(req, NULL, 0); // Response body can be empty
    return ESP_OK;
}

/* Send HTTP response with a run-time generated html consisting of
 * a list of all files and folders under the requested path.
 * In case of SPIFFS this returns empty list when path is any
 * string other than '/', since SPIFFS doesn't support directories */
static esp_err_t http_resp_dir_html(httpd_req_t* req, const char* dirpath)
{
    char entrypath[FILE_PATH_MAX];
    char entrysize[16];
    // const char *entrytype;

    struct dirent* entry;
    struct stat    entry_stat;

    int toggle = 0;

    DIR*         dir         = opendir(dirpath);
    const size_t dirpath_len = strlen(dirpath);

    /* Retrieve the base path of file storage to construct the full path */
    strlcpy(entrypath, dirpath, sizeof(entrypath));

    if (!dir)
    {
        ESP_LOGE(TAG, "Failed to stat dir : %s", dirpath);
        /* Respond with 404 Not Found */
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "Directory does not exist");
        return ESP_FAIL;
    }

    /* Send HTML file header */
    httpd_resp_sendstr_chunk(req, "<!DOCTYPE html>"
                                  "<html lang=\"en\">\n"
                                  "<head>\n"
                                  "<meta charset=\"UTF-8\">\n"
                                  "<meta name=\"viewport\" content=\"width=device-width, "
                                  "initial-scale=1.0\">\n"
                                  "<title>Retro Box Announcements</title>\n"
                                  "<style>"
                                  "body {"
                                  "  background-image: url('/RetroBox.svgz');"
                                  "  background-size: cover;"
                                  "  background-repeat: no-repeat;"
                                  "  background-position: center top;"
                                  "  overflow: scroll;"
                                  "  min-height: 200vh;"
                                  "  margin-left: 5vh;"
                                  "  font-family: Arial, sans-serif;"
                                  "}"
                                  ".dir-table {"
                                  "  border: 2px solid #840000;"
                                  "  border-collapse: collapse;"
                                  "  width: 90%;"
                                  "  margin-left: 5vh;"
                                  "}"
                                  ".dir-table th, .dir-table td {"
                                  "  border: 2px solid #840000;"
                                  "  color: #840000;"
                                  "  padding-left: 5vh;"
                                  "  padding-right: 10px;"
                                  "}"
                                  "  .content {padding-top: 120vh; margin-left: 5vh;}"
                                  "</style>"
                                  "</head><body>"
                                  "<div class=\"content\">");

    /* Get handle to embedded file upload script */
    extern const unsigned char upload_script_start[] asm("_binary_upload_script_html_start");
    extern const unsigned char upload_script_end[] asm("_binary_upload_script_html_end");
    const size_t               upload_script_size = (upload_script_end - upload_script_start);

    /* Add file upload form and script which on execution sends a POST request to
     * /upload */
    httpd_resp_send_chunk(req, (const char*) upload_script_start, upload_script_size);

    /* Send file-list table definition and column labels */
    httpd_resp_sendstr_chunk(req, "<table class=\"dir-table\" border=\"1\">"
                                  "<col width=\"500px\" /><col width=\"150px\" /><col "
                                  "width=\"30px\" /><col width=\"500px\" />"
                                  "<col width=\"150px\" /><col width=\"30px\" />"
                                  "<thead><tr><th>Name</th><th>Size "
                                  "(Bytes)</th><th>Delete</th><th>Name</th><th>Size "
                                  "(Bytes)</th><th>Delete</th></tr></thead>"
                                  "<tbody>");

    /* Iterate over all files / folders and fetch their names and sizes */
    while ((entry = readdir(dir)) != NULL)
    {
        // entrytype = (entry->d_type == DT_DIR ? "directory" : "file");
        toggle ^= 1;
        strlcpy(entrypath + dirpath_len, entry->d_name, sizeof(entrypath) - dirpath_len);
        if (stat(entrypath, &entry_stat) == -1)
        {
            ESP_LOGE(TAG, "Failed to stat %s", entry->d_name);
            continue;
        }
        sprintf(entrysize, "%ld", entry_stat.st_size);
        ESP_LOGI(TAG, "Found %s (%s bytes)", entry->d_name, entrysize);

        if (!IS_FILE_EXT(entry->d_name, "mp3"))
        { // no mp3, so skip
            toggle ^= 1;
            continue;
        };

        /* Send chunk of HTML file containing table entries with file name and size
         */
        if (toggle)
            httpd_resp_sendstr_chunk(req, "<tr>");
        httpd_resp_sendstr_chunk(req, "<td>");
        // httpd_resp_sendstr_chunk(req, req->uri);
        // httpd_resp_sendstr_chunk(req, entry->d_name);
        // if (entry->d_type == DT_DIR) {
        //  httpd_resp_sendstr_chunk(req, "/");
        // }
        // httpd_resp_sendstr_chunk(req, "\">");
        httpd_resp_sendstr_chunk(req, entry->d_name);
        httpd_resp_sendstr_chunk(req, "</td><td>");
        httpd_resp_sendstr_chunk(req, entrysize);
        httpd_resp_sendstr_chunk(req, "</td><td>");
        httpd_resp_sendstr_chunk(req, "<form method=\"post\" action=\"/delete");
        httpd_resp_sendstr_chunk(req, req->uri);
        httpd_resp_sendstr_chunk(req, entry->d_name);
        httpd_resp_sendstr_chunk(req, "\"><button type=\"submit\">Delete</button></form>");
        httpd_resp_sendstr_chunk(req, "</td>");
        if (!toggle)
            httpd_resp_sendstr_chunk(req, "</tr>\n");
    }
    closedir(dir);

    /* Finish the file list table */
    httpd_resp_sendstr_chunk(req, "</tbody></table></div>");

    /* Send remaining chunk of HTML file to complete it */
    httpd_resp_sendstr_chunk(req, "</body></html>");

    /* Send empty chunk to signal HTTP response completion */
    httpd_resp_sendstr_chunk(req, NULL);
    return ESP_OK;
}

/* Set HTTP response content type according to file extension */
// static esp_err_t set_content_type_from_file(httpd_req_t *req,
//                                             const char *filename) {
//  if (IS_FILE_EXT(filename, ".pdf")) {
//    return httpd_resp_set_type(req, "application/pdf");
//  } else if (IS_FILE_EXT(filename, ".html")) {
//    return httpd_resp_set_type(req, "text/html");
//  } else if (IS_FILE_EXT(filename, ".jpeg")) {
//    return httpd_resp_set_type(req, "image/jpeg");
//  } else if (IS_FILE_EXT(filename, ".ico")) {
//    return httpd_resp_set_type(req, "image/x-icon");
//  }
/* This is a limited set only */
/* For any other type always set as plain text */
//  return httpd_resp_set_type(req, "text/plain");
//}

/* Copies the full path into destination buffer and returns
 * pointer to path (skipping the preceding base path) */
static const char* get_path_from_uri(char* dest, const char* base_path, const char* uri,
                                     size_t destsize)
{
    const size_t base_pathlen = strlen(base_path);
    size_t       pathlen      = strlen(uri);

    const char* quest = strchr(uri, '?');
    if (quest)
    {
        pathlen = MIN(pathlen, quest - uri);
    }
    const char* hash = strchr(uri, '#');
    if (hash)
    {
        pathlen = MIN(pathlen, hash - uri);
    }

    if (base_pathlen + pathlen + 1 > destsize)
    {
        /* Full path string won't fit into destination buffer */
        return NULL;
    }

    /* Construct full path (base + path) */
    strcpy(dest, base_path);
    strlcpy(dest + base_pathlen, uri, pathlen + 1);

    /* Return pointer to path, skipping the base */
    return dest + base_pathlen;
}

/* Handler to download a file kept on the server */
static esp_err_t download_get_handler(httpd_req_t* req)
{
    char filepath[FILE_PATH_MAX];
    // FILE *fd = NULL;
    struct stat file_stat;

    const char* filename =
        get_path_from_uri(filepath, ((struct file_server_data*) req->user_ctx)->base_path, req->uri,
                          sizeof(filepath));
    if (!filename)
    {
        ESP_LOGE(TAG, "Filename is too long");
        /* Respond with 500 Internal Server Error */
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Filename too long");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Filename: %s", filename);
    /* If name has trailing '/', respond with directory contents */
    if (filename[strlen(filename) - 1] == '/')
    {
        return http_resp_dir_html(req, filepath);
    }

    if (stat(filepath, &file_stat) == -1)
    {
        /* If file not present on SPIFFS check if URI
         * corresponds to one of the hardcoded paths */
        if (strcmp(filename, "/index.html") == 0)
        {
            return index_html_get_handler(req);
        }
        else if (strcmp(filename, "/favicon.ico") == 0)
        {
            return favicon_get_handler(req);
        }
        else if (strcmp(filename, "/ircodes.html") == 0)
        {
            return html_ir_codes_handler(req);
        }
        ESP_LOGE(TAG, "Failed to stat file : %s", filepath);
        /* Respond with 404 Not Found */
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File does not exist");
        return ESP_FAIL;
    }

    return ESP_OK;
}

/* Handler to upload a file onto the server */
static esp_err_t upload_post_handler(httpd_req_t* req)
{
    char        filepath[FILE_PATH_MAX];
    FILE*       fd = NULL;
    struct stat file_stat;

    /* Skip leading "/upload" from URI to get filename */
    /* Note sizeof() counts NULL termination hence the -1 */
    const char* filename =
        get_path_from_uri(filepath, ((struct file_server_data*) req->user_ctx)->base_path,
                          req->uri + sizeof("/upload") - 1, sizeof(filepath));
    if (!filename)
    {
        /* Respond with 500 Internal Server Error */
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Filename too long");
        return ESP_FAIL;
    }

    /* Filename cannot have a trailing '/' */
    if (filename[strlen(filename) - 1] == '/')
    {
        ESP_LOGE(TAG, "Invalid filename : %s", filename);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Invalid filename");
        return ESP_FAIL;
    }

    if (stat(filepath, &file_stat) == 0)
    {
        ESP_LOGE(TAG, "File already exists : %s", filepath);
        /* Respond with 400 Bad Request */
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "File already exists");
        return ESP_FAIL;
    }

    /* File cannot be larger than a limit */
    if (req->content_len > MAX_FILE_SIZE)
    {
        ESP_LOGE(TAG, "File too large : %d bytes", req->content_len);
        /* Respond with 400 Bad Request */
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                            "File size must be less than " MAX_FILE_SIZE_STR "!");
        /* Return failure to close underlying connection else the
         * incoming file content will keep the socket busy */
        return ESP_FAIL;
    }

    fd = fopen(filepath, "w");
    if (!fd)
    {
        ESP_LOGE(TAG, "Failed to create file : %s", filepath);
        /* Respond with 500 Internal Server Error */
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to create file");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Receiving file : %s...", filename);

    /* Retrieve the pointer to scratch buffer for temporary storage */
    char* buf = ((struct file_server_data*) req->user_ctx)->scratch;
    int   received;

    /* Content length of the request gives
     * the size of the file being uploaded */
    int remaining = req->content_len;

    while (remaining > 0)
    {

        ESP_LOGI(TAG, "Remaining size : %d", remaining);
        /* Receive the file part by part into a buffer */
        if ((received = httpd_req_recv(req, buf, MIN(remaining, SCRATCH_BUFSIZE))) <= 0)
        {
            if (received == HTTPD_SOCK_ERR_TIMEOUT)
            {
                /* Retry if timeout occurred */
                continue;
            }

            /* In case of unrecoverable error,
             * close and delete the unfinished file*/
            fclose(fd);
            unlink(filepath);

            ESP_LOGE(TAG, "File reception failed!");
            /* Respond with 500 Internal Server Error */
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to receive file");
            return ESP_FAIL;
        }

        /* Write buffer content to file on storage */
        if (received && (received != fwrite(buf, 1, received, fd)))
        {
            /* Couldn't write everything to file!
             * Storage may be full? */
            fclose(fd);
            unlink(filepath);

            ESP_LOGE(TAG, "File write failed!");
            /* Respond with 500 Internal Server Error */
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                "Failed to write file to storage");
            return ESP_FAIL;
        }

        /* Keep track of remaining size of
         * the file left to be uploaded */
        remaining -= received;
    }

    /* Close file upon upload completion */
    fclose(fd);
    ESP_LOGI(TAG, "File reception complete");

    /* Redirect onto root to see the updated file list */
    httpd_resp_set_status(req, "303 See Other");
    httpd_resp_set_hdr(req, "Location", "/");
#ifdef CONFIG_EXAMPLE_HTTPD_CONN_CLOSE_HEADER
    httpd_resp_set_hdr(req, "Connection", "close");
#endif
    httpd_resp_sendstr(req, "File uploaded successfully");
    return ESP_OK;
}

/* Handler to delete a file from the server */
static esp_err_t delete_post_handler(httpd_req_t* req)
{
    char        filepath[FILE_PATH_MAX];
    struct stat file_stat;

    /* Skip leading "/delete" from URI to get filename */
    /* Note sizeof() counts NULL termination hence the -1 */
    const char* filename =
        get_path_from_uri(filepath, ((struct file_server_data*) req->user_ctx)->base_path,
                          req->uri + sizeof("/delete") - 1, sizeof(filepath));
    if (!filename)
    {
        /* Respond with 500 Internal Server Error */
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Filename too long");
        return ESP_FAIL;
    }

    /* Filename cannot have a trailing '/' */
    if (filename[strlen(filename) - 1] == '/')
    {
        ESP_LOGE(TAG, "Invalid filename : %s", filename);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Invalid filename");
        return ESP_FAIL;
    }

    if (stat(filepath, &file_stat) == -1)
    {
        ESP_LOGE(TAG, "File does not exist : %s", filename);
        /* Respond with 400 Bad Request */
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "File does not exist");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Deleting file : %s", filename);
    /* Delete file */
    unlink(filepath);

    /* Redirect onto root to see the updated file list */
    httpd_resp_set_status(req, "303 See Other");
    httpd_resp_set_hdr(req, "Location", "/");
#ifdef CONFIG_EXAMPLE_HTTPD_CONN_CLOSE_HEADER
    httpd_resp_set_hdr(req, "Connection", "close");
#endif
    httpd_resp_sendstr(req, "File deleted successfully");
    return ESP_OK;
}

/* Handler for submit buttons. Parses POST data
 */
static esp_err_t submit_handler(httpd_req_t* req)
{
    int         ret;
    int         remaining = req->content_len;
    char*       key_val_pair;
    char*       key;
    const char* submit_key = "submit_button=";
    char*       found_submit;
    int         submit_button_val = 0;

    char*        value;
    unsigned int ind;
    int          default_channel = 0;
    int          default_volume = 0;

    int count = 0;

    uint32_t ir_address = 0;
    uint16_t ir_codes[MAX_NUM_IR_CODES];
    int      num_ir_codes = 0;

    static stream_t stations[CONFIG_NUM_STATIONS]
        __attribute__((section(".dram1"))); // Place in PSRAM

    ESP_LOGI(TAG, "Retrieving form data\n");
    while (remaining > 0)
    {
        if ((ret = httpd_req_recv(req, buf, MIN(remaining, sizeof(buf)))) <= 0)
        {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT)
            {
                continue; // Retry on timeout
            }
            return ESP_FAIL; // Return error on failure
        }
        remaining -= ret;
        buf[ret] = '\0'; // Null-terminate the buffer

        url_decode(buf);

        // Process form data in 'buf' (e.g., parse key-value pairs)
        ESP_LOGI(TAG, "Received data:\n%s\n", buf);

        // Determine which submit button was clicked
        found_submit = strstr(buf, submit_key);
        if (found_submit)
        {
            found_submit += strlen(submit_key); // Move to value start
            submit_button_val = (int) *found_submit - '0';
            ESP_LOGI(TAG, "Submit button %d clicked", submit_button_val);
        }
        else
        {
            ESP_LOGE(TAG, "No submit button key found");
            return ESP_FAIL;
        }

        if (submit_button_val == 1)
        { // Setup stations
            ESP_LOGI(TAG, "Setup stations");

            // Split into key / value pairs
            key_val_pair = strtok(buf, "&");
            do
            {
                // ESP_LOGI(TAG, "Key, value: %s", key_val_pair);
                // Split key / value
                key      = key_val_pair;
                value    = strchr(key_val_pair, '=');
                *value++ = '\0';

                ind = (*key++ - '0') * 10;
                ind += *key++ - '0';

                ESP_LOGI(TAG, "Index:Key:value %02d %s:%s", ind, key, value);

                // Fill stations struct
                if (strcmp(key, "name") == 0)
                    strcpy(stations[ind].name, value);
                else if (strcmp(key, "uri") == 0)
                    strcpy(stations[ind].uri[0], value);
                else if (strcmp(key, "type") == 0)
                    stations[ind].link_pattern = atoi(value) + 2;
                else if (strcmp(key, "ispl") == 0)
                    stations[ind].via_playlist = (strcmp(value, "on") == 0) ? true : false;
                else if (strcmp(key, "default_channel") == 0)
                    default_channel = clamp(atoi(value) - 1, 0, 15);
                else if (strcmp(key, "default_volume") == 0)
                    default_volume = clamp(atoi(value), 0, 100);

            } while ((key_val_pair = strtok(NULL, "&")) != NULL);
            ESP_LOGI(TAG, "End of form data\n");

            ESP_LOGI(TAG, "Default channel is:%d", default_channel);

            scan_set_start();
            set_default_channel(default_channel);
            set_default_volume(default_volume);
            for (ind = 0; ind < CONFIG_NUM_STATIONS; ind++)
            {
                ESP_LOGI(TAG, "STAT[%02d] %s:%s:%d,%s", ind, stations[ind].name,
                         stations[ind].uri[0], (int) stations[ind].link_pattern,
                         stations[ind].via_playlist ? "true" : "false");
                set_next_station(&stations[ind]);
            }
            scan_set_finish();

            /* Redirect onto index to redisplay the form */
            httpd_resp_set_status(req, "303 See Other");
            httpd_resp_set_hdr(req, "Location", "/index.html");
            httpd_resp_sendstr(req, "Form data retreived");
        }
    }

    if (submit_button_val == 2)
    { // Setup IR codes
        ESP_LOGI(TAG, "Setup IR codes");

        // Split into key / value pairs
        key_val_pair = strtok(buf, "&");
        do
        {
            // ESP_LOGI(TAG, "Key, value: %s", key_val_pair);
            // Split key / value
            key      = key_val_pair;
            value    = strchr(key_val_pair, '=');
            *value++ = '\0';

            ind = (*key++ - '0') * 10;
            ind += *key++ - '0';

            ESP_LOGI(TAG, "Index:Key:value %02d %s:%s", ind, key, value);

            // Fill ir codes struct
            if (strcmp(key, "ir_address") == 0)
            { // address of IR remote control
                ir_address = hex_str_to_uint32(value, 8);
            };
            if (strcmp(key, "ir_code") == 0)
            {
                if (ind <= MAX_NUM_IR_CODES)
                {
                    ir_codes[ind] = (uint16_t) hex_str_to_uint32(value, 4);
                    num_ir_codes++;
                };
            };

        } while ((key_val_pair = strtok(NULL, "&")) != NULL);
        ESP_LOGI(TAG, "End of form data\n");

        web_ir_codes_file = fopen(IR_CODES_FILE_NAME, "wb");
        if (!web_ir_codes_file)
        {
            ESP_LOGE(TAG, "Failed to open IR codes file");
            return ESP_FAIL;
        }
        ESP_LOGI(TAG, "Got IR remote address: %lX:", ir_address);
        if (fwrite(&ir_address, sizeof(uint32_t), 1, web_ir_codes_file) != 1)
        {
            ESP_LOGE(TAG, "Failed to write to file");
            fclose(web_ir_codes_file);
            return ESP_FAIL;
        };
        for (count = 0; count < num_ir_codes; count++)
        {
            ESP_LOGI(TAG, "IR Code[%d]: %X", count, ir_codes[count]);
            if (fwrite(&ir_codes[count], sizeof(uint16_t), 1, web_ir_codes_file) != 1)
            {
                ESP_LOGE(TAG, "Failed to write to file");
                fclose(web_ir_codes_file);
                return ESP_FAIL;
            };
        };
        fclose(web_ir_codes_file);

        /* Redirect onto index to redisplay the form */
        httpd_resp_set_status(req, "303 See Other");
        httpd_resp_set_hdr(req, "Location", "/ircodes.html");
        httpd_resp_sendstr(req, "Form data retreived");
    }
    return ESP_OK;
}

// Start the web server and register URI handlers
esp_err_t start_webserver(const char* base_path)
{
    static struct file_server_data* server_data = NULL;
    if (server_data)
    {
        ESP_LOGE(TAG, "File server already started");
        return ESP_ERR_INVALID_STATE;
    }

    /* Allocate memory for server data */
    server_data = heap_caps_calloc(1, sizeof(struct file_server_data), MALLOC_CAP_SPIRAM);
    if (!server_data)
    {
        ESP_LOGE(TAG, "Failed to allocate memory for server data");
        return ESP_ERR_NO_MEM;
    }
    strlcpy(server_data->base_path, base_path, sizeof(server_data->base_path));

    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    /* Use the URI wildcard matching function in order to
     * allow the same handler to respond to multiple different
     * target URIs which match the wildcard scheme */
    config.uri_match_fn = httpd_uri_match_wildcard;

    ESP_LOGI(TAG, "Starting HTTP Server on port: '%d'", config.server_port);
    if (httpd_start(&server, &config) != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to start file server!");
        return ESP_FAIL;
    }

    /* URI handler for getting background image */
    httpd_uri_t background_svgz = {
        .uri = "/RetroBox.svgz", .method = HTTP_GET, .handler = svgz_get_handler, .user_ctx = NULL};
    httpd_register_uri_handler(server, &background_svgz);

    /* URI handler for getting uploaded files */
    httpd_uri_t file_download = {
        .uri      = "/*", // Match all URIs of type /path/to/file
        .method   = HTTP_GET,
        .handler  = download_get_handler,
        .user_ctx = server_data // Pass server data as context
    };
    httpd_register_uri_handler(server, &file_download);

    /* URI handler for uploading files to server */
    httpd_uri_t file_upload = {
        .uri      = "/upload/*", // Match all URIs of type /upload/path/to/file
        .method   = HTTP_POST,
        .handler  = upload_post_handler,
        .user_ctx = server_data // Pass server data as context
    };
    httpd_register_uri_handler(server, &file_upload);

    /* URI handler for deleting files from server */
    httpd_uri_t file_delete = {
        .uri      = "/delete/*", // Match all URIs of type /delete/path/to/file
        .method   = HTTP_POST,
        .handler  = delete_post_handler,
        .user_ctx = server_data // Pass server data as context
    };
    httpd_register_uri_handler(server, &file_delete);

    /* URI handler for gathering form data */
    httpd_uri_t submit_form = {
        .uri      = "/submit", // Match all URIs of type /delete/path/to/file
        .method   = HTTP_POST,
        .handler  = submit_handler,
        .user_ctx = server_data // Pass server data as context
    };
    httpd_register_uri_handler(server, &submit_form);

    return ESP_OK;
};

// Task to run the web server needed to control web server scheduling priority
void web_server_task(void* pvParameter)
{
    start_webserver("/spiffs");
    while (1)
    {
        vTaskDelay(portMAX_DELAY);
    }
}
