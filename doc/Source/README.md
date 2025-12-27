# Station structure




# relink audio


} else if (cx_handle->work_mode == BT_MODE) {
                    ESP_LOGI(TAG, "[ * ] Enter WIFI mode");
                    cx_handle->work_mode = WIFI_MODE;
                    if (g_a2dp_connect_state == true) {
                        periph_bt_pause(cx_handle->bt_periph);

                        audio_pipeline_pause(pipeline);
                        audio_pipeline_stop(pipeline);
                        audio_pipeline_wait_for_stop(pipeline);
                        audio_pipeline_unlink(pipeline);
                        vTaskDelay(300 / portTICK_RATE_MS);

                        const char *link_tag[4] = {"http", "mp3", "filter", "i2s"};
                        audio_pipeline_relink(pipeline, &link_tag[0], 4);
                        audio_pipeline_set_listener(g_coex_handle->pipeline, evt_if);
                        audio_pipeline_run(pipeline);
                    }
                } else if (cx_handle->work_mode == WIFI_MODE) {
                    ESP_LOGI(TAG, "[ * ] Enter BT mode");
                    cx_handle->work_mode = BT_MODE;
                    audio_pipeline_pause(pipeline);
                    audio_pipeline_stop(pipeline);
                    audio_pipeline_wait_for_stop(pipeline);
                    audio_pipeline_unlink(pipeline);
                    vTaskDelay(300 / portTICK_RATE_MS);

                    const char *link_tag[3] = {"bt", "filter", "i2s"};
                    audio_pipeline_relink(g_coex_handle->pipeline, &link_tag[0], 3);
                    audio_pipeline_set_listener(g_coex_handle->pipeline, evt_if);
                    audio_pipeline_run(pipeline);
                    if (g_a2dp_connect_state == true) {
                        periph_bt_play(cx_handle->bt_periph);
                    }
                }
                break;




audio_pipeline_breakup_elements(player->pipeline, player->currentCodec);
char *list[] =......
ESP_LOGW(TAG, "switching Decoder to %s", player->codecs[type].name);
audio_pipeline_relink(player->pipeline, list, 4);
audio_pipeline_set_listener(player->pipeline, player->event_if);	

#Buttons, Rotary Encoders & Potiometers

##Volume control
Start up priority

0 = Rotary encoder, buttons -> Lowest -> Config -> Potiometer -> Highest

Afterwords

Lastest event changes volume

##Channel setting


#IR Remote
## File struture with address, commands and
   ESP audio event data

2 bytes address
Max code num 
4 bytes: 2 bytes ESP audio event data, 2 bytes IR command

#IR Remote Codes (dnt remote)
T7 device tester shows opposite ending, e.g. 08F7 instead of F708
Address is F708

|Key |Command|ESP event|
|----|-------|---------|
|Mute|F50A|0043|
|Power|F40B|0000|
|1|FF01|0101|
|2|FD02|0102|
|3|FC03|0103|
|4|FB04|0104|
|5|FA05|0105|
|6|F906|0106|
|7|F807|0107|
|8|F708|0108|
|9|F609|0109|
|Back|E21D|0000|
|0|FF00|0100|
|-/--|E817|010A|
|Left arrow|EA15|0020|
|Up arrow|ED12|0000|
|Right arrow|EB14|0010|
|Select|E11E|0000|
|Down arrow|EC13|0000|
|Play|F10E|0000|
|Stop|E31C|0000|
|Vol+|BE41|0001|
|Vol-|BD42|0002|
|Store|EF10|0000|
|Recall|B04F|0000|
|Browse|EE11|0000|
|Mode|E718|0000|

#IR Remote Codes (teachable remote)
Address is FE01

|Key |Command|ESP event|
|----|-------|---------|
|Mute|BE41|0043|
|Power|BF40|0000|
|1|B14E|0101|
|2|F20D|0102|
|3|F30C|0103|
|4|B54A|0104|
|5|F609|0105|
|6|F708|0106|
|7|B946|0107|
|8|FA05|0108|
|9|FB04|0109|
|Back|BD42|0000|
|0|FE01|0100|
|Left arrow|AE51|0000|
|Up arrow|E916|0010|
|Right arrow|AF50|0000|
|OK|EC13|0000|
|Down arrow|E51A|0020|
|Vol+|E718|0001|
|Vol-|EF10|0002|
|Chan+|B44B|0020|
|Chan-|B04F|0010|
|Set (black)|BC43|0000|
|APPS|F00F|0000|
|Menu|B34C|0000|
|Home|EE11|0000|
|Timer|FF00|010A|

#IR Remote Codes (DUAL remote)
Address is FD02

|Key |Command|ESP event|
|----|-------|---------|
|Mute|FD02|0043|
|Power|E21D|0000|
|1|F10E|0101|
|2|F00F|0102|
|3|F30C|0103|
|4|ED12|0104|
|5|EC13|0105|
|6|EF10|0106|
|7|E916|0107|
|8|E817|0108|
|9|EB14|0109|
|0|E41B|0100|
|-/--|E718|010A|
|Left arrow|F50A|0000|
|Up arrow|F609|0010|
|Right arrow|F708|0000|
|Select|F40B|0000|
|Down arraw|FE01|0020|
|Vol+|FA05|0001|
|Vol-|F807|0002|

## IR frame formats

|Technics|Value|
|--------|-----|
|Frequency|36 kHz?|
|Coding|Pulse distance, Timing identical to MATSUSHITA|
|Frame|1 start bit + 22 data bits + 1 stop bit|
|Data|11 commando bits + 11 invertierted command bits|
|Start bit|3488µs pulse, 3488µs pause|
|0 bit| 	872µs pulse, 872µs pause|
|1 bit| 	872µs pulse, 2616µs Pause|
|Stop bit| 	872µs pulse|
|Repetition| 	none
|Key repetition / N-times repetition of the original frame after 40ms pause|
|Bit order| 	LSB first?| 


|NEC|Value|
|--------|-----|
|Frequency|36 kHz / 38 kHz|
|Coding|Pulse distance|
|Frame|1 Start bit + 32 data bits + 1 stop bit|
|Daten NEC|8 address bits + 8 invertied adress bits + 8 command bits + 8 inverted command bits|
|Data ext.|NEC 16 adsress bits + 8 command-Bits + 8 inverted command bits|
|Start bit|9000µs Pulse, 4500µs Pause|
|0 bit|560µs Pulse, 560µs Pause|
|1 bit|560µs Pulse, 1690µs Pause|
|Stop bit|560µs Pulse|
|Repetition|none|
|Key repetition|9000µs pulse, 2250µs pause, 560µs pulse, ~100ms pause|
|Bit order|LSB first| 


# Icons for GUI and web
Safed in SPIFFS 

pause
play
skip next
skip previous
replay
stop
loop
volume up
volume down
volume mute 



