# RetroBox

## License
Refer to LICENSE.md

## Known Issues (pcm5102a_mux_board)
1. The power supply is not separated from USB power and in circuit
programming can damage the ESP32  
   So remove the ESP32 or disconnect DC power before connecting to USB

## Known Issues (pcm5102a_board)
### Issues
1. I2C SCL connected to non-RTCIO pin
2. POT1 and POT2 connected to non-ADC pins
3. Powerconnector pinout (+/-) unusual.

### Work arounds:

1. Connect GPIO41 and GPIO14
   Drawback: cannot use IR receiver
2. Connect potiometer to GPIO09 and GPIO10
   Connect GPIO09 to GPIO40 and GPIO10 to GPIO39
   Pin15 to Pin36 and Pin16 to Pin37
   Drawback: cannot connect Ethernet module
3. Populate the connector on the PCB bottom side
   No drawback.

### 100% corrected:

1. Swap GPIO41 and GPIO14
2. Swap GPIO39 and GPIO10,  
   swap GPIO40 and GPIO09
3. Populate the connector on the PCB bottom side

**Cuts**

1. GPIO39 close to C704
2. GPIO40 close to C701
3. GPIO41 long trace, cut twice and expose trace to U702
4. GPIO09 close to J604
5. GPIO10 close to J604
6. GPIO14 clsoe to J703

**Added wiring**

|GPIO     |ESP Pin|Signal    |Connector|
|:---------|:-------|:----------|:--------|
|GPIO09|15|POT1|J701.2|
|GPIO10|16|POT2|J702.2|
|GPIO14|20|I2C.SCL|U702.22|
|GPIO39|36|ETH.SPI_CS|J604.5|
|GPIO40|37|ETH.INT|J604.6|
|GPIO41|38|IR|J703.2|



#Test Status

|Board              |Test status           |Result                     |
|-------------------|----------------------|-----------------------------------|
|pcm5102a_mux_board |Tested                |Missing 5V power isolation         |
|                   |Ethernet W5500        |100% OK                                   |
|pcm5102a_board     |Tested                |Faulty GPIO asignment, needs rework|
|                   |Ethernet W5500        |                                   |
|tas5805m_board     |Tested                |Faulty GPIO asignment, needs rework|

# Roadmap

### LCD display
Only screens with controller ST7796S will be supported

### Touch Controller
Only touch controller XPT2046 supported

# Hardware
### IR remote sensor
   VS1838b and compatible IR sensors.
   For connections refer to the schematics.  

   ![VS1838_IRreceiver](pictures/VS1838_IRreceiver.png)

### Potiometers
   Potiometer inputs (ESP32-S3 ADCs). Up to 2 potiometers
   with 10k resistance are supported.
   One potiometer is for station tuning, the other
   for volume control (Only TAS5805m).

### Buttons
Buttons are connected to the TCA9555 I2C port expander. No debounce hardware is needed as the software takes care of signal debouncing. Up to
16 buttons or a roatary decoder with integrated push button and up to 13 buttons can be connected. 

### Rotary Encoder
   A single mechanical rotary AB encoder connected to TCA9555 I2C port expander
   is supported

### Ethernet Adapter
   Supported SPI Ethernet modules: W5500, DM9051, KSZ8851SNL
   Only W5500 tested 

## Board Pinouts

### RetroBox (Board with PCM5102A codec)

| Component | Signal    | Devkit C |   | PCM5102A Board |   |
|-----------|-----------|----------|---|----------------|---|
|           |           | IO       |Pin|Connector       |Pin|
|Decoder    | I2S SCLK  | GPIO07   | 7 | J304           | 3 |
|           | I2S SDO   | GPIO08   | 8 |                | 4 |
|           | I2S LRCK  | GPIO16   | 9 |                | 5 |
|           | I2S MCLK  | GPIO17   |10 | J501           | 1 |
|           | Mute      | GPIO42   |39 | -              | - |
|Keypad     | I2C SCL   | GPIO14   |20 | -              | - |
|           | I2C SDA   | GPIO03   |13 | -              | - |
|           | POT1      | ADC1_CH9 |16 | J702           | 2 |
|           | POT2      | ADC1_CH8 |15 | J701           | 2 |
|           | IR        | GPIO41   |38 | J703           | 2 |
|Ethernet   | SPI CLK   | GPIO13   |19 | J604           | 2 |
|           | SPI MOSI  | GPIO12   |18 |                | 3 |
|           | SPI MISO  | GPIO11   |17 |                | 4 |
|           | SPI CS    | GPIO39   |36 |                | 5 |
|           | INT       | GPIO40   |37 |                | 6 |
|Screen     | DISP SCK  | GPIO05   | 5 | J401           | 5 |
|           | DISP SDI  | GPIO04   | 4 |                | 7 |
|           | DISP SDO  | GPIO06   | 6 |                | 4 |
|           | DISP DC/RS| GPIO18   |11 |                | 8 |
|           | DISP CS   | GPIO08   |12 |                |10 |
|           | DISP RESET| GPIO02   |40 |                | 9 |
|           | DISP LED  | GPIO21   |27 |                | 1 |
|           | TOUCH CS  | GPIO47   |28 |                | 2 |
|           | TOUCH IRQ | GPIO48   |29 |                | 3 |

Screen:
On the screen module connect with jumpers:

|Screen Jumpers | |
|---------------|-|
|T_DO	        |   D_SDO|
|T_DIN	        |   D_SDI|
|T_CLK	        |   D_SCK|

Display SDO is equal to MISO and SDI is equal to MOSI with
the diplay as slave.

### Board with TAS5805m codec

| Component | Signal    | Devkit C |   | TAS5805m Board |   |
|-----------|-----------|----------|---|----------------|---|
|           |           | IO       |Pin|Connector       |Pin|
|Decoder    | I2S SCLK  | GPIO15   | 8 | J303           | 3 |
|           | I2S SDO   | GPIO07   | 7 |                | 5 |
|           | I2S LRCK  | GPIO16   | 9 |                | 4 |
|           | I2S MCLK  | -        | - | -              | - |
|           | I2C SCL   | GPIO05   | 5 | -              | - |
|           | I2C SDA   | GPIO06   | 6 | -              | - |
|           | FAULT     | GPIO14   |20 | -              | - |
|           | PDN       | GPIO04   | 4 | -              | - |
|Keypad     | I2C SCL   | GPIO02   |40 | -              | - |
|           | I2C SDA   | GPIO03   |13 | -              | - |
|           | POT1      | ADC1_CH0 |41 | J703           | 2 |
|           | POT2      | ADC1_CH7 |12 | J704           | 2 |
|           | IR        | GPIO46   |14 | J702           | 2 |
|Ethernet   | SPI CLK   | GPIO13   |19 | J604           | 2 |
|           | SPI MOSI  | GPIO12   |18 |                | 3 |
|           | SPI MISO  | GPIO11   |17 |                | 4 |
|           | SPI CS    | GPIO10   |16 |                | 5 |
|           | INT       | GPIO09   |15 |                | 6 |
|Screen     | DISP SCK  | GPIO40   |37 | J401           | 5 |
|           | DISP SDI  | GPIO41   |38 |                | 7 |
|           | DISP SDO  | GPIO21   |27 |                | 3 |
|           | DISP DC/RS| GPIO42   |39 |                | 8 |
|           | DISP CS   | GPIO18   |11 |                | 10|
|           | DISP RESET| GPIO17   |10 |                | 9 |
|           | DISP LED  | GPIO39   |36 |                | 4 |
|           | TOUCH CS  | GPIO47   |28 |                | 2 |
|           | TOUCH IRQ | GPIO48   |29 |                | 1 |

### Booombox (old board with TAS5805m codec, no potiometers, IR patched)

| Component | Signal    | Devkit C |   | TAS5805m Board |   |
|-----------|-----------|----------|---|----------------|---|
|           |           | IO       |Pin|Connector       |Pin|
|Decoder    | I2S SCLK  | GPIO15   | 8 | J303           | 3 |
|           | I2S SDO   | GPIO07   | 7 |                | 5 |
|           | I2S LRCK  | GPIO16   | 9 |                | 4 |
|           | I2S MCLK  | GPIO17   |10 |                | 7 |
|           | I2C SCL   | GPIO05   | 5 | -              | - |
|           | I2C SDA   | GPIO06   | 6 | -              | - |
|           | FAULT     | GPIO14   |20 | -              | - |
|           | PDN       | GPIO04   | 4 | -              | - |
|Keypad     | I2C SCL   | GPIO02   |40 | -              | - |
|           | I2C SDA   | GPIO03   |13 | -              | - |
|           | IR        | GPIO01   |41 | J (patched)    | 2 |
|Ethernet   | SPI CLK   | GPIO13   |19 | J604           | 2 |
|           | SPI MOSI  | GPIO12   |18 |                | 3 |
|           | SPI MISO  | GPIO11   |17 |                | 4 |
|           | SPI CS    | GPIO10   |16 |                | 5 |
|           | INT       | GPIO09   |15 |                | 6 |
|Screen     | DISP SCK  | GPIO40   |37 | J401           | 5 |
|           | DISP SDI  | GPIO41   |38 |                | 7 |
|           | DISP SDO  | GPIO21   |27 |                | 3 |
|           | DISP DC/RS| GPIO42   |39 |                | 8 |
|           | DISP CS   | GPIO18   |11 |                | 10|
|           | DISP RESET| GPIO08   |12 |                | 9 |
|           | DISP LED  | GPIO39   |36 |                | 4 |
|           | TOUCH CS  | GPIO47   |28 |                | 2 |
|           | TOUCH IRQ | GPIO48   |29 |                | 1 |

### Notes
**Devkit C:**
The pins shown are for the 44 pin version.
You can use a 40 pin version as well, just leave one connector
socket at every edge open. Devkit pin numbers change accordingly.
Caution!  
The devkit module header distance needs to be 25.4mm

**Screen:**
On the screen module connect with jumpers:

|Screen Jumpers | |
|---------------|-|
|T_DO	        |   D_SDO|
|T_DIN	        |   D_SDI|
|T_CLK	        |   D_SCK|

Display SDO is equal to MISO and SDI is equal to MOSI with
the diplay as slave.

## Connecting to the Internet
If Ethernet is enabled the software first tries to connect to the
Ethernet. If this fails (no adapter connected to ESP SPI or Ethernet cable not plugged in) connecting with WiFi in station mode is tried.
If this also fails a WiFi SoftAP (access point) is started, an
announcement "no netowrk" is played and a webpage for WiFi provisioning is started. After retrieving data input into that web page the ESP32 is reset.
 
## Change configurations

Bash scripts support changing conficuration for different boards. Note  
that both PCM5102A_board and PCM5102A_mux_board use conf_PCM5102A.
Select the multiplexing feature of PCM5102A_mux_board in kconfig.  


|   Board    |Script       |
|------------|-------------|
|PCM5102A    |conf_PCM5102A|
|TAS5805M old|conf_Boombox |
|TAS5805M    |conf_TAS5805m|


