/**
 * @file net_connect.h
 * @version 0.1
 * @author Cbaurtx
 * @date 19.04.2025
 * @copyright cbaurtx
 * @brief Header of module to connect to the Internet
 * @license MIT
 * @details
 * Module to connect to the Internet. First try to connect via Ethernet
 * (which can be disabled with kconfig), if this fails revert to WiFi in station
 * mode. If this also fails start a WiFi SoftAP and a web server. The served
 * site prompts the user for WiFi credentials. After the WiFi credentials are
 * recieved it saves them in NVS and reboots.
 */

#ifndef NET_CONNECT_H
#define NET_CONNECT_H

#include <esp_err.h>

/**
 * @brief Connect to the Internet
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
esp_err_t internet_connect(void);

#endif
