# **ATV TestCards via ESP32**

This test pattern generator is based on an ESP32 DEVKIT V1.
The model I am using is an ELEGOO ESP32-WROOM-32.

With a text :

![Exemple_1](pictures/Exemple_1.jpg)


Without any text :

![Exemple_2](pictures/Exemple_2.jpg)

## FUNCTIONALITY:

Composite PAL Video Output: GPIO 25 (D25)

Audio Output: GPIO 26 (D26) via a 10 kΩ / 1 kΩ voltage divider

Button 1 (Test Patterns): between GPIO 18 (D18) and GND

Button 2 (Audio): between GPIO 19 (D19) and GND

Preferences are saved in Flash memory and can be updated via a local HTML page (via a USB connection).

### 11 test patterns available, with the option to overlay text:

1. Black
2. White
3. PM5544 (4:3)
4. PM5644 (16:9)
5. SMPTE
6. EBU
7. FuBK
8. FuBK PALplus (16:9)
9. White dots
10. Black dots
11. B&W gradient bars

### Configurable text of the following type:

F1UBL#JN08XS#144.750MHz

The # symbol is used to force a line break

### Four sound modes:

1. Mute
2. Morse CW (adjustable tone and speed)
3. Tone 1 (adjustable tone)
4. Tone 2 (adjustable tone)

## INSTALLATION:

Follow these steps to compile and upload the program to the ESP32 board using the Arduino IDE:

1. Install ESP32 support

• Go to Tools > Board > Boards Manager...

• Search for "esp32" (by Espressif Systems).

• Important: You must select version 2.0.14 (or 2.0.17) from the drop-down menu before clicking Install (do not choose version 3.x, as it is incompatible with the video driver).

• Then, select your board under Tools > Board > esp32 > DOIT ESP32 DEVKIT V1 (this works for both the 30-pin and 38-pin versions).

2. Install the PAL color video library:
[https://github.com/stefaon/ESP32CompositeColorVideoATV](https://github.com/stefaon/ESP32CompositeColorVideoATV)

• Download the library's ZIP archive from GitHub (green "<> Code" button > "Download ZIP").

• In the Arduino IDE, go to Sketch > Include Library > Add .ZIP Library... and select the downloaded file.

## HARDWARE:

Schematic diagram for ESP with 30 and 38 pins:

![Cablage_ESP32_DEVKIT_1_30_broches](pictures/Cablage_ESP32_DEVKIT_1_30_broches.jpg)

![Cablage_ESP32_DEVKIT_1_38_broches](pictures/Cablage_ESP32_DEVKIT_1_38_broches.jpg)

Assembly on a Veroboard-type prototyping board:

![Veroboard_avec_composants](pictures/Veroboard_avec_composants.png)

Preparing the board:

![Veroboard_sans_composants](pictures/Veroboard_sans_composants.png)

## USAGE:
The test pattern and sound should be generated as soon as the ESP is connected.

The first button allows you to cycle through different test patterns; a long press on this button toggles the visibility of the configurable text.

The second button allows you to select the desired sound mode.

Configuration can be performed either directly within the `.ino` file or—once your computer is connected to the ESP32—by opening the `config_atv.html` page in a web browser such as Chrome.

Open the HTML file:

![MireHTML1](pictures/MireHTML1.png)

Connect the ESP32:

![MireHTML2](pictures/MireHTML2.png)

Then you make the change and click on send and save (envoyer et sauvegarder).

![MireHTML3](pictures/MireHTML3.png)

