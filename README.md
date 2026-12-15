# Hi from Heaven

An interactive gravestone that lets you spend a few seconds with someone you miss. Bring your hand close, and a fictional grandfather appears on a small screen to smile, wave, nod, sip his tea, or look up from an old photograph.

![Hi from Heaven demo](assets/demo-full.gif)

Project blog post: https://helenamoisme.github.io/hi-from-heaven/

## Design goals

Last month I watched a lot of travel vlogs about the Day of the Dead in Guanajuato, Mexico, a city I have visited and loved. They reminded me of my favorite movie, *Coco*, and of how we stay close to family members who have died through small things: a song they loved, an old photo, a story told again to someone younger. I wanted to make a gravestone that feels like a place where you can visit someone. It is small enough to sit on a desk, so instead of walking up to it, you reach toward it. When your hand comes within about 10 cm, a fictional grandfather appears on the screen and smiles, waves, nods, sips his tea, or looks up from an old photograph. I chose these ordinary gestures because small habits are often what I remember most vividly about family. Each visit plays a different clip, and when the screen goes dark there is a pause before the next visit.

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

1. **Print the enclosure.** Print [`enclosure/Gravestone-Shell-Screwless.stl`](enclosure/Gravestone-Shell-Screwless.stl) and [`enclosure/Removable-Back-Screwless.stl`](enclosure/Removable-Back-Screwless.stl). The back cover press-fits into the shell, so no screws are needed.
2. **Wire the sensor.** Connect the HC-SR04 straight to the TTGO with the four jumper wires, following the Fritzing diagram above.
3. **Set up the Arduino IDE.**
   - Install the ESP32 board package and select a board that matches the TTGO T-Display.
   - Install the **TFT_eSPI** and **TJpg_Decoder** libraries.
   - Configure TFT_eSPI for the TTGO T-Display (in TFT_eSPI's `User_Setup_Select.h`, enable the `Setup25_TTGO_T_Display.h` setup).
4. **Upload the code.** Open [`firmware/HiFromHeavenVideo/HiFromHeavenVideo.ino`](firmware/HiFromHeavenVideo/HiFromHeavenVideo.ino) and upload it. `GrandpaClips.h` holds the JPEG frames for the five clips, and `build_opt.h` sets the SPI host the display uses.
5. **Assemble.** Place the TTGO behind the display window and the sensor behind the two round holes, run the USB cable through the side opening, and press the back cover on.
6. **Try it.** Hold your hand about 10 cm in front of the sensor. The screen wakes and plays a clip, then goes dark after your hand leaves.

## How the code works

- The ESP32 sends a trigger pulse on GPIO 25 and times the echo on GPIO 26.
- Two valid readings in a row at or below 100 mm wake the screen. While a clip plays, a wider 130 mm range keeps it awake if your hand moves a little.
- The five clips share 89 JPEG frames stored in flash. Each clip is a timeline of frame numbers played at 18 fps, so held poses reuse the same image and the clips fit in memory.
- After a clip finishes and your hand has left, the backlight turns off and the next visit plays another clip.

