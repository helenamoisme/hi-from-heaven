# Hi from Heaven

An interactive gravestone that lets you spend a few seconds with someone you miss. Bring your hand close, and a fictional grandfather appears on a small screen to smile, wave, nod, sip his tea, or look up from an old photograph.

![Hi from Heaven demo](assets/demo-full.gif)

Project blog post: https://helenamoisme.github.io/hi-from-heaven/

## Design goals

I wanted to make a gravestone that says hi back. When you reach toward it, a grandfather appears on the screen and waves, nods, or sips his tea. Each visit shows something different, because the little everyday habits are what we remember most about the people we miss.

## Materials

- LILYGO TTGO T-Display (ESP32 with a built-in 240 × 135 screen)
- HC-SR04 ultrasonic distance sensor
- 4 female-to-female jumper wires
- USB cable for power and uploading
- 3D-printed enclosure (front shell and removable back cover)

## Circuit

![Fritzing diagram](assets/circuit.svg)

Editable Fritzing file: [`assets/hi-from-heaven-circuit.fzz`](assets/hi-from-heaven-circuit.fzz)

## How to build it

1. 3D print the two STL files in [`enclosure/`](enclosure/).
2. Wire the HC-SR04 to the TTGO as shown in the Fritzing diagram.
3. In the Arduino IDE, install the ESP32 boards plus the **TFT_eSPI** and **TJpg_Decoder** libraries. In TFT_eSPI's `User_Setup_Select.h`, enable `Setup25_TTGO_T_Display.h`. Then upload [`firmware/HiFromHeavenVideo/`](firmware/HiFromHeavenVideo/).
4. Put the board and sensor in the shell and press on the back cover.

## How the code works

- The ESP32 sends a trigger pulse on GPIO 25 and times the echo on GPIO 26.
- Two valid readings in a row at or below 100 mm wake the screen. While a clip plays, a wider 130 mm range keeps it awake if your hand moves a little.
- The five clips share 89 JPEG frames stored in flash. Each clip is a timeline of frame numbers played at 18 fps, so held poses reuse the same image and the clips fit in memory.
- After a clip finishes and your hand has left, the backlight turns off and the next visit plays another clip.

