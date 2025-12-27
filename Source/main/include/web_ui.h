/**
 * @file web_ui.h
 * @version 0.1
 * @author Cbaurtx
 * @date 07.05.2025
 * @copyright cbaurtx
 * @brief Module with Retrobox web interface
 * @license MIT license
 * @details
 * Module with Retrobox web interface, There are three web pages zo
 * setuo internet streaming stations, to upload the station annoucements
 * and setting up the codes of the IR remote control. The web server task
 * runs at low priority not to compromize playing the audio stream.
 */

#ifndef WEB_SERVER_H
#define WEB_SERVER_H

/**
 * @brief Task running the Retrobox web server
 * @details Call this function to setup and initialize the webserver
 * task.
 */
void web_server_task(void* pvParameter);

#endif // WEB_SERVER_H
