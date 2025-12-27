/**
 * @file stations.h
 * @version 0.9
 * @author  Cbaurtx
 * @date    27.07.2024
 * @copyright MIT License
 * @brief header listing of straming URLs (later to be replaced by NVS)
 *
 * LICENSE
 * This file is part of Retrobox.
 *
 * Boombox is free software: you can redistribute it and/or modify it
 * under the terms of the MIT License. Check file LICENSE for details
 *
 * Boombox is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.
 *
 * DESCRIPTION
 * Create binary file with stations
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#define STATION_FILE_NAME "stations"

#define MAX_NUM_URIS 5

enum stream_types {http, https, spiffs};
enum link_patterns {none, spif, aac, flc, mp3, ogg};

typedef struct stream_t {
    char name[16];
    char title[16];
    char uri[MAX_NUM_URIS][128];
    bool via_playlist;
    enum stream_types stream_type;
    enum link_patterns pattern;
} stream_t;


int main(void) {

const uint8_t default_channel = 6;  // Caution: 0 equals channel 1 in the web UI
const uint8_t default_volume = 25;

const stream_t stations[] = {
    [0] = {
        .name = "Bayern_1",
        .title = "",
        .uri = {"https://dispatcher.rndfnk.com/br/br1/obb/mp3/mid", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [1] = {
        .name = "Bayern_2",
        .title = "",
        .uri = {"https://dispatcher.rndfnk.com/br/br2/live/mp3/mid", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [2] = {
        .name = "Bayern_3",
        .title = "",
        .uri = {"https://dispatcher.rndfnk.com/br/br3/live/mp3/mid", "", "", "", ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [3] = {
        .name = "Bayern_24",
        .title = "",
        .uri = {"https://dispatcher.rndfnk.com/br/br24/live/mp3/mid", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [4] = {
        .name = "Bayern_Klassik",
        .title = "",
        .uri = {"https://dispatcher.rndfnk.com/br/brklassik/live/mp3/high", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [5] = {
        .name = "Bayern_Heimat",
        .title = "",
        .uri = {"https://dispatcher.rndfnk.com/br/brheimat/live/mp3/mid", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [6] = {
        .name = "Deutschlandfunk",
        .title = "",
        .uri = {"https://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3?aggregator=web", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [7] = {
        .name = "BBC_World",
        .title = "",
        .uri = {"https://stream.live.vc.bbcmedia.co.uk/bbc_world_service",
            "", "", "",
            ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [8] = {
        .name = "KUSC_Classic",
        .title = "",
        .uri = {"http://128.mp3.kusc.live/", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [9] = {
       .name = "WRTI_Jazz",
       .title = "",
       .uri = {"https://wrti-live.streamguys1.com/jazz-mp3", "", "", "",
               ""},
       .via_playlist = false,
       .stream_type = https,
       .pattern = mp3,
    },
    [10] = {
        .name = "WRTI_Classic",
        .title = "",
        .uri = {"https://wrti-live.streamguys1.com/classical-mp3", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [11] = {
        .name = "SWR_Kultur",
        .title = "",
        .uri = {"https://liveradio.swr.de/sw282p3/swr2/", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [12] = {
        .name = "ORF",
        .title = "",
        .uri = {"https://orf-live.ors-shoutcast.at/oe1-q1a.m3u", "", "", "",
                ""},
        .via_playlist = true,
        .stream_type = https,
        .pattern = mp3,
    },
    [13] = {
        .name = "SRF_4_News",
        .title = "",
        .uri = {"http://stream.srg-ssr.ch/drs4news/mp3_128.m3u", "", "", "",
                ""},
        .via_playlist = true,
        .stream_type = https,
        .pattern = mp3,
    },
    [14] = {
        .name = "NDR_Info",
        .title = "",
        .uri = {"https://icecast.ndr.de/ndr/ndrinfo/niedersachsen/mp3/128/stream.mp3", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = mp3,
    },
    [15] = {
        .name = "SWR_Aktuell",
        .title = "",
        .uri = {"https://liveradio.swr.de/sw331ch/swraktuell/", "", "", "",
                ""},
        .via_playlist = false,
        .stream_type = https,
        .pattern = aac,
    },
};

FILE *file = fopen(STATION_FILE_NAME, "wb");
    if (file == NULL) {
        perror("Failed to open file");
        return -1;
    }

    // Write the default channel
    size_t written = fwrite(&default_channel, sizeof(default_channel), 1, file);

    // Write the default volume
    written = fwrite(&default_volume, sizeof(default_volume), 1, file);

    // Write the struct to the file in binary
    written = fwrite(stations, sizeof(stations), 1, file);
    fclose(file);
    if (written != 1) {
        perror("Failed to write struct to file");
        return -1;
    }
    return 0;
}
