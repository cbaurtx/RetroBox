/**
 * @file net_connect.c
 * @version 0.1
 * @author Cbaurtx
 * @date 18.04.2025
 * @copyright cbaurtx
 * @brief plain C module to connect to the internet
 * @license MIT license
 * @details
 * Module to connect to the internet. First try to connect via Ethernet
 * (which can be disabled with kconfig), if this fails revert to WiFi in station
 * mode. If this also fails start a WiFi SoftAP and a web server. The served
 * site prompts the user for WiFi credentials. After the WiFi credentials are
 * recieved it saves them in NVS and reboots.
 * This code is derived from Espressif examples
 */
#include "esp_check.h"
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "ethernet_init.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "lwip/err.h"
#include "lwip/sys.h"

#include "sdkconfig.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "http_helpers.h"

#define HC_SSID "mySSID"
#define HC_PASSWORD "myPassword"

#if CONFIG_ESP_WPA3_SAE_PWE_HUNT_AND_PECK
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_HUNT_AND_PECK
#define ESP_H2E_IDENTIFIER ""
#elif CONFIG_ESP_WPA3_SAE_PWE_HASH_TO_ELEMENT
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_HASH_TO_ELEMENT
#define ESP_H2E_IDENTIFIER CONFIG_ESP_WIFI_PW_ID
#elif CONFIG_ESP_WPA3_SAE_PWE_BOTH
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_BOTH
#define ESP_H2E_IDENTIFIER CONFIG_ESP_WIFI_PW_ID
#endif
#if CONFIG_ESP_WIFI_AUTH_OPEN
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_OPEN
#elif CONFIG_ESP_WIFI_AUTH_WEP
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WEP
#elif CONFIG_ESP_WIFI_AUTH_WPA_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA2_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA2_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA_WPA2_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA_WPA2_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA3_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA3_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA2_WPA3_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA2_WPA3_PSK
#elif CONFIG_ESP_WIFI_AUTH_WAPI_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WAPI_PSK
#endif

/* FreeRTOS event group to signal when we are connected*/
static EventGroupHandle_t s_wifi_event_group;

/* The event group allows multiple bits for each event, but we only care about
 * two events:
 * - we are connected to the AP with an IP
 * - we failed to connect after the maximum amount of retries */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

static const char* TAG = "net_connect.c";

static int                         s_retry_num  = 0;
static uint8_t                     eth_port_cnt = 0;
static esp_eth_handle_t*           eth_handles;
static esp_netif_t*                eth_netifs[1];
static esp_eth_netif_glue_handle_t eth_netif_glues[1];
static bool                        eth_connected;

/**
 * @briet init netif
 * @details
 * Initialze the network interface (netif) and the network event loop
 * @return
 *         - ESP_OK   netif inirialzed
 *         - ESP_FAIL
 */
static esp_err_t netif_init(void)
{
    // Initialize TCP/IP network interface aka the esp-netif
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "Could not create a network interface");
    //  Create default event loop that running in background
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG,
                        "Could not create default event loop");
    return ESP_OK;
}

/**
 * @brief Ethernet event handler
 * @details Handle connect, disconnect, start and stop events
 *
 * */
static void eth_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id,
                              void* event_data)
{
    uint8_t mac_addr[6] = {0};
    /* get the ethernet driver handle from event data */
    esp_eth_handle_t eth_handle = *(esp_eth_handle_t*) event_data;

    switch (event_id)
    {
        case ETHERNET_EVENT_CONNECTED:
            ESP_ERROR_CHECK_WITHOUT_ABORT(esp_eth_ioctl(eth_handle, ETH_CMD_G_MAC_ADDR, mac_addr));
            ESP_LOGI(TAG, "Ethernet Link is up");
            ESP_LOGI(TAG, "Ethernet HW Addr %02x:%02x:%02x:%02x:%02x:%02x", mac_addr[0],
                     mac_addr[1], mac_addr[2], mac_addr[3], mac_addr[4], mac_addr[5]);
            break;
        case ETHERNET_EVENT_DISCONNECTED:
            ESP_LOGI(TAG, "Ethernet Link is down");
            break;
        case ETHERNET_EVENT_START:
            ESP_LOGI(TAG, "Ethernet started");
            break;
        case ETHERNET_EVENT_STOP:
            ESP_LOGI(TAG, "Ethernet stopped");
            break;
        default:
            break;
    }
}

/**
 * @brief IP event handler
 * @details Handle get IP address events
 */
static void got_ip_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id,
                                 void* event_data)
{
    ip_event_got_ip_t* event           = (ip_event_got_ip_t*) event_data;
    eth_connected                      = true;
    const esp_netif_ip_info_t* ip_info = &event->ip_info;

    ESP_LOGI(TAG, "Ethernet Got IP Address");
    ESP_LOGI(TAG, "~~~~~~~~~~~");
    ESP_LOGI(TAG, "ETHIP:" IPSTR, IP2STR(&ip_info->ip));
    ESP_LOGI(TAG, "ETHMASK:" IPSTR, IP2STR(&ip_info->netmask));
    ESP_LOGI(TAG, "ETHGW:" IPSTR, IP2STR(&ip_info->gw));
    ESP_LOGI(TAG, "~~~~~~~~~~~");
}

/**
 * @brief WiFi station mode event handler
 * @details Handle WiFi events when running WiFi in station mode
 */
static void wifi_sta_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id,
                                   void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START)
    {
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_connect()); // WiFi was started so try to connect to
                                                           // access point
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    { // connection lost, try
      // to reconnect
        if (s_retry_num < CONFIG_STA_CONNECT_MAX_RETRY)
        {
            ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_connect());
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the access point");
        }
        else
        {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG, "connect to the AP fail");
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        // WiFi connected and IP assigned
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

/**
 * @brief WiFi SoftAP mode event handler
 * @details Handels WiFi SoftAP events station joined and station disconnected
 */
static void wifi_ap_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id,
                                  void* event_data)
{
    if (event_id == WIFI_EVENT_AP_STACONNECTED)
    {
        wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
        ESP_LOGI(TAG, "station " MACSTR " join, AID=%d", MAC2STR(event->mac), event->aid);
    }
    else if (event_id == WIFI_EVENT_AP_STADISCONNECTED)
    {
        wifi_event_ap_stadisconnected_t* event = (wifi_event_ap_stadisconnected_t*) event_data;
        ESP_LOGI(TAG, "station " MACSTR " leave, AID=%d, reason=%d", MAC2STR(event->mac),
                 event->aid, event->reason);
    }
}

/**
 * @brief Wait for IP assignment
 * @details Wait until an IP address was asigned or the timeout expired
 * @param timeout_ms Timeout in milliseconds
 * @return ESP_OK (success) or ESP_FAIL(no success)
 */
static esp_err_t wait_for_ip(uint32_t timeout_ms)
{
    uint32_t       elapsed_time   = 0;
    const uint32_t check_interval = 100; // Check every 100 ms

    while (!eth_connected && elapsed_time < timeout_ms)
    {
        vTaskDelay(pdMS_TO_TICKS(check_interval));
        elapsed_time += check_interval;
    }
    if (eth_connected)
    {
        ESP_LOGI(TAG, "Ethernet is connected to the network");
        return ESP_OK;
    }
    else
    {
        ESP_LOGW(TAG, "Timed out waiting for an IP address");
        return ESP_FAIL;
    }
}

/**
 * @brief Connect to Ethernet
 * @details Connect to Ethernet. Only a single SPI Ethernet port is supported
 * @return
 *         - ESP_OK   Ethernet was connected
 *         - ESP_FAIL Ethernet connect failed (not connected)
 */
static esp_err_t eth_connect(void)
{
    // Initialize TCP/IP network interface aka the esp-netif
    // ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "Could not init network interface");
    // Create default event loop that running in background
    // ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "Could not create event loop");
    // init and start netif (network interface)
    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_ETH();
    eth_netifs[0]          = esp_netif_new(&cfg);

    // init the SPI Ethernet adapter
    if (ext_eth_init(&eth_handles, &eth_port_cnt) != ESP_OK)
    {
        if (eth_handles == NULL)
            ESP_LOGW(TAG, "No Ethernet adampter connected");

        ESP_LOGW(TAG, "ext_eth_init failed");
        return ESP_FAIL;
    }

    // Attach Ethernet driver to TCP/IP stack (netif)
    eth_netif_glues[0] = esp_eth_new_netif_glue(eth_handles[0]);
    ESP_RETURN_ON_ERROR(esp_netif_attach(eth_netifs[0], eth_netif_glues[0]), TAG,
                        "Coukd not glue driver to network interface");
    // Register user defined event handers
    ESP_RETURN_ON_ERROR(
        esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, &eth_event_handler, NULL), TAG,
        "Could not register event handler");
    ESP_RETURN_ON_ERROR(
        esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, &got_ip_event_handler, NULL), TAG,
        "Could not register event handler");

    // Start Ethernet driver state machine
    ESP_RETURN_ON_ERROR(esp_eth_start(eth_handles[0]), TAG, "Could not start driver state machine");
    eth_connected = false; // Event handler will set this to true upon connection event
    ESP_RETURN_ON_ERROR(wait_for_ip(CONFIG_ETH_CONNECT_TIMEOUT_MS), TAG, "Faild to get IP address");
    return ESP_OK;
};

/**
 * @brief Srop and clean up Ethernet
 * @details Cleanup Ethernet (Driver, eventhandler and glue); detach driver from
 *          netif, but leave netif itslef intact
 * @return ESP_OK (success) or ESP_FAIL(no success)
 */
static esp_err_t eth_disconnect(void)
{
    esp_err_t err;

    ESP_LOGI(TAG, "stop and deinitialize Ethernet network...");

    // Stop Ethernet driver state machine and destroy netif
    if (eth_handles == NULL)
        return ESP_FAIL;

    err = esp_eth_stop(eth_handles[0]);
    if (err == ESP_FAIL)
    {
        ESP_LOGW(TAG, "esp_eth_stop failed");
        return ESP_FAIL;
    };
    ESP_LOGI(TAG, "esp_eth_stop OK");

    err = esp_eth_del_netif_glue(eth_netif_glues[0]);
    if (err == ESP_FAIL)
    {
        ESP_LOGW(TAG, "esp_eth_del_netif_glue failed");
        return ESP_FAIL;
    };
    ESP_LOGI(TAG, "esp_eth_del_netif_glue OK");

    err = esp_event_handler_unregister(IP_EVENT, IP_EVENT_ETH_GOT_IP, got_ip_event_handler);
    if (err == ESP_FAIL)
    {
        ESP_LOGW(TAG, "esp_event_handler_unregister IP failed");
        return ESP_FAIL;
    };
    ESP_LOGI(TAG, "Unregister IP event handler OK");

    err = esp_event_handler_unregister(ETH_EVENT, ESP_EVENT_ANY_ID, eth_event_handler);
    if (err == ESP_FAIL)
    {
        ESP_LOGW(TAG, "esp_event_handler_unregister ANY_ID failed");
        return ESP_FAIL;
    };
    ESP_LOGI(TAG, "Unregister any ID handler OK");

    esp_netif_destroy(eth_netifs[0]);

    err = ext_eth_deinit(eth_handles, 1);
    if (err == ESP_FAIL)
    {
        ESP_LOGW(TAG, "ext_eth_deinit failed");
        return ESP_FAIL;
    };
    ESP_LOGI(TAG, "Ethernet driver deinitialize OK");

    err = esp_eth_driver_uninstall(eth_handles[0]);
    if (err == ESP_FAIL)
    {
        ESP_LOGW(TAG, "esp_eth_driver_uninstall failed");
        return ESP_FAIL;
    };
    ESP_LOGI(TAG, "Ethernet driver uninstall OK");

    return ESP_OK;
};

/** Function to get WiFi configuration and output it to log (ESP_LOGI) */
static void log_wifi_config_sta(void)
{
    wifi_config_t wifi_config;
    // Get the Wi-Fi configuration for STA mode
    if (esp_wifi_get_config(WIFI_IF_STA, &wifi_config) == ESP_OK)
    {
        ESP_LOGI(TAG, "Configured SSID: %s", wifi_config.sta.ssid);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to get Wi-Fi configuration");
    }
}

static esp_err_t wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();

    // #ifndef CONFIG_EXT_USE_SPI_ETHERNET
    //  ESP_ERROR_CHECK(esp_netif_init());
    //  ESP_ERROR_CHECK(esp_event_loop_create_default());
    // #endif
    esp_netif_t* wifi_sta = esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_sta_event_handler, NULL, &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_sta_event_handler, NULL, &instance_got_ip));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
#ifdef CONFIG_HC_CREDENTIALS // for debug and development only
    wifi_config_t wifi_config = {
        .sta =
            {
                .ssid     = HC_SSID,
                .password = HC_PASSWORD,
                /* Authmode threshold resets to WPA2 as default if password
                 * matches WPA2 standards (password len => 8). If you want to
                 * connect the device to deprecated WEP/WPA networks, Please set
                 * the threshold value to WIFI_AUTH_WEP/WIFI_AUTH_WPA_PSK and set
                 * the password with length and format matching to
                 * WIFI_AUTH_WEP/WIFI_AUTH_WPA_PSK standards.
                 */
                .threshold.authmode = ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD,
                .sae_pwe_h2e        = ESP_WIFI_SAE_MODE,
                .sae_h2e_identifier = ESP_H2E_IDENTIFIER,
            },
    };
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
#endif // CONFIG_HC_CREDENTIALS

    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_sta finished.");

    /* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or
     * connection failed for the maximum number of re-tries (WIFI_FAIL_BIT). The
     * bits are set by event_handler() (see above) */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE, pdFALSE, 2000 / portTICK_PERIOD_MS);

    /* xEventGroupWaitBits() returns the bits before the call returned, hence we
     * can test which event actually happened. */
    if (bits & WIFI_CONNECTED_BIT)
    {
        ESP_LOGI(TAG, "WiFi connected in station mode");
        log_wifi_config_sta();
        return ESP_OK;
    }
    else if (bits & WIFI_FAIL_BIT)
    {
        ESP_LOGI(TAG, "Cannot connect to WiFi in station mode");
        log_wifi_config_sta();
    }
    else
    {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
    }
    ESP_ERROR_CHECK(esp_wifi_disconnect());
    ESP_ERROR_CHECK(esp_wifi_stop());
    ESP_ERROR_CHECK(esp_wifi_deinit());
    ESP_ERROR_CHECK(esp_wifi_clear_default_wifi_driver_and_handlers(wifi_sta));
    esp_netif_destroy_default_wifi(wifi_sta);
    ESP_ERROR_CHECK(esp_event_loop_delete_default());
    return ESP_FAIL;
}

/** Function to start an ESP WiFi SoftAP. Use credentials defined with kconfig
 * */
static void start_wifi_soft_ap(void)
{
    ESP_LOGI(TAG, "Starting SoftAP...");

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_LOGI(TAG, "Netif intialized");
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    // ESP_LOGI(TAG, "ESP event loop created");
    esp_netif_t* netif_wifi_ap = esp_netif_create_default_wifi_ap();
    ESP_LOGI(TAG, "Netif created");

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_LOGI(TAG, "Wifi SoftAP initialized");

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                        &wifi_ap_event_handler, NULL, NULL));
    ESP_LOGI(TAG, "Wifi SoftAP event handler registered");

    wifi_config_t wifi_config = {
        .ap =
            {
                .ssid           = CONFIG_ESP_WIFI_AP_SSID,
                .ssid_len       = strlen(CONFIG_ESP_WIFI_AP_SSID),
                .channel        = CONFIG_ESP_WIFI_CHANNEL,
                .password       = CONFIG_ESP_WIFI_AP_PASSWORD,
                .max_connection = CONFIG_ESP_MAX_STA_CONN,
#ifdef CONFIG_ESP_WIFI_SOFTAP_SAE_SUPPORT
                .authmode    = WIFI_AUTH_WPA3_PSK,
                .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
#else /* CONFIG_ESP_WIFI_SOFTAP_SAE_SUPPORT */
                .authmode = WIFI_AUTH_WPA2_PSK,
#endif
                .pmf_cfg =
                    {
                        .required = true,
                    },
            },
    };
    if (strlen(CONFIG_ESP_WIFI_AP_PASSWORD) == 0)
    {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_LOGI(TAG, "Wifi SoftAP configured");

    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "wifi_init_softap finished\nSSID: %s\nchannel: %d", CONFIG_ESP_WIFI_AP_SSID,
             CONFIG_ESP_WIFI_CHANNEL);

    // Get the IP address, netmask, and gateway from Kconfig
    const char* ip_str      = CONFIG_ESP_SOFTAP_IP_ADDRESS;
    const char* netmask_str = CONFIG_ESP_SOFTAP_NETMASK;
    const char* gateway_str = CONFIG_ESP_SOFTAP_GATEWAY;

    ESP_LOGI(TAG, "Configure TCP/IP");

    esp_netif_ip_info_t ip_info;
    // Parse IP, Netmask, and Gateway strings into IP4_ADDR format
    uint8_t ip1, ip2, ip3, ip4;
    sscanf(ip_str, "%hhd.%hhd.%hhd.%hhd", &ip4, &ip3, &ip2, &ip1);

    // Store the parsed IP into the addr field as a 32-bit integer
    ip_info.ip.addr = (ip1 << 24) | (ip2 << 16) | (ip3 << 8) | ip4;
    ESP_LOGI(TAG, "IP address (hex): %lx", ip_info.ip.addr);

    // Parsing Netmask (e.g., "255.255.255.0")
    uint8_t nm1, nm2, nm3, nm4;
    sscanf(netmask_str, "%hhd.%hhd.%hhd.%hhd", &nm4, &nm3, &nm2, &nm1);
    ip_info.netmask.addr = (nm1 << 24) | (nm2 << 16) | (nm3 << 8) | nm4;
    ESP_LOGI(TAG, "Netmask (hex): %lx", ip_info.netmask.addr);

    // Parsing Gateway (e.g., "192.168.1.1")
    uint8_t gw1, gw2, gw3, gw4;
    sscanf(gateway_str, "%hhd.%hhd.%hhd.%hhd", &gw4, &gw3, &gw2, &gw1);
    ip_info.gw.addr = (gw1 << 24) | (gw2 << 16) | (gw3 << 8) | gw4;
    ESP_LOGI(TAG, "Gateway (hex): %lx", ip_info.gw.addr);

    ESP_ERROR_CHECK(esp_netif_dhcps_stop(netif_wifi_ap));
    ESP_ERROR_CHECK(esp_netif_set_ip_info(netif_wifi_ap, &ip_info));
    // ESP_ERROR_CHECK(esp_netif_set_hostname(netif_wifi_ap, "ESP32-SoftAP"));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(netif_wifi_ap));
    ESP_LOGI(TAG, "ESP AP started with IP: " IPSTR, IP2STR(&ip_info.ip));
}

// HTML page response
static const char html_page[] = "<!DOCTYPE html><html><head><title>Wi-Fi Setup</title></head>"
                                "<body><h1>Setup WiFi access point credentials</h1>"
                                "<h2>Enter Wi-Fi Credentials</h2>"
                                "<form action=\"/wifi\" method=\"post\">"
                                "SSID: <input type=\"text\" name=\"ssid\"><br><br>"
                                "Password: <input type=\"password\" name=\"password\"><br><br>"
                                "<input type=\"submit\" value=\"Save and connect\">"
                                "</form></body></html>";

static const char html_page2[] = "<!DOCTYPE html><html><head><title>Wi-Fi Setup</title></head>"
                                 "<body><h1>Setup WiFi access point credentials</h1>"
                                 "<h2>Wi-Fi Credentials received, rebooting device</h2>"
                                 "</body></html>";

/// Handler for serving the HTML page
static esp_err_t get_handler(httpd_req_t* req)
{
    httpd_resp_send(req, html_page, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

/// Handler for processing the POST request
static esp_err_t post_handler(httpd_req_t* req)
{
    char buf[100];
    int  len = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if ((len <= 0) || (len >= 99))
    {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    buf[len] = '\0'; // Null-terminate
    url_decode(buf);

    // Extract SSID and password (simple parsing)
    char ssid[32] = {0}, password[64] = {0};

    sscanf(buf, "ssid=%31[^&]&password=%63s", ssid, password);

    ESP_LOGI(TAG, "Received SSID: %s", ssid);
    ESP_LOGI(TAG, "Received Password: %s", password);

    httpd_resp_send(req, html_page2, HTTPD_RESP_USE_STRLEN);
    vTaskDelay(pdMS_TO_TICKS(1000)); // so the server can send response

    wifi_config_t wifi_config = {};
    strcpy((char*) wifi_config.sta.ssid, ssid);
    strcpy((char*) wifi_config.sta.password, password);

    // Apply the new Wi-Fi config
    ESP_ERROR_CHECK(esp_wifi_stop());
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));

    ESP_LOGI(TAG, "Reboot ESP");
    esp_restart();
    return ESP_OK;
}

/// Start the web server
static httpd_handle_t start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t server = NULL;

    if (httpd_start(&server, &config) == ESP_OK)
    {
        httpd_uri_t get_page = {
            .uri = "/", .method = HTTP_GET, .handler = get_handler, .user_ctx = NULL};
        httpd_register_uri_handler(server, &get_page);

        httpd_uri_t post_wifi = {
            .uri = "/wifi", .method = HTTP_POST, .handler = post_handler, .user_ctx = NULL};
        httpd_register_uri_handler(server, &post_wifi);
    }
    return server;
}

/**
 * @brief Function to connect to the Internet.
 * @details First, connect via Ethernet if this
 * fails revert to WiFi in station mode. If this also fails start an ESP32
 * SoftAP and server a webpage for the user to input WiFi credentials. After
 * receiving the WiFi credentials store them in NVS and reboot.
 * This function is not blocking so the calling function can react, e.g.
 * with an audio file being played
 * @return
 *         - ESP_OK   Ethernet was connected
 *         - ESP_FAIL Ethernet connect failed (not connected)
 */
esp_err_t internet_connect(void)
{
    // Wait so we do not try to connect while power is not stable yet at poweron
    vTaskDelay(CONFIG_WAIT_BEFORE_CONNECT * 1000 / portTICK_PERIOD_MS);
    netif_init();
#ifdef CONFIG_EXT_USE_SPI_ETHERNET
    // Try to connect to ethernet
    ESP_LOGI(TAG, "Try to connect via Ethernet");
    if (eth_connect() == ESP_OK)
    {
        ESP_LOGI(TAG, "Connected via Ethernet");
        return ESP_OK;
    }
    eth_disconnect(); // Ethernet connect failed, so clean up
#endif                // CONFIG_EXT_USE_SPI_ETHERNET

    // Try to connect to WiFi
    ESP_LOGI(TAG, "Try to connect via WiFi");
    if (wifi_init_sta() == ESP_OK)
    {
        ESP_LOGI(TAG, "Connected via WiFi in station mode");
        ESP_LOGI(TAG, "Returning from internet_init");
        return ESP_OK;
    }
    /* Connecting to WiFi access point failed
      Start WiFi access point and web server for user input of WiFi credentials */
    ESP_LOGI(TAG, "Start WiFi access point");
    start_wifi_soft_ap();
    ESP_LOGI(TAG, "Start web server");
    start_webserver();
    return ESP_FAIL;
}
