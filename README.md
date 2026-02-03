```
IMPORTANT:

* After flashing the code, a new network called ‘bambufan’ will appear.
Connect to this network, then first go to the setup page and select your timezone, save.
After that, configure the Wi-Fi and save the settings.

* This fan isn’t meant for cooling—it’s more of a fun, decorative desk gadget.

The code desing to be compatible with  XIAO seeed studio eesp32 c6, but might work with c3 too,


This firmware turns your ESP32-based device into a Wi-Fi–connected servo clock.

After powering on, the device creates a setup Wi-Fi network where you can configure:

Your timezone
Night mode (to disable automatic movement at night)
Night start/end hours
Optional half-hour rotation
Once connected, the clock syncs the current time from the internet (NTP) and automatically rotates the servo:

On every full hour (number of turns matches the hour)
Optionally every half hour
Automatically pauses during night mode hours
You can also control it via the serial console:

rotate_now – immediately rotate to the current hour
wifi_reset – clear Wi-Fi settings and restart setup mode


```
----
model can be found here: <br>
assembly guide: https://youtu.be/3txguBZeIT0?si=oyfy0MdX7wVboZ4H <br>
3D model: https://makerworld.com/en/models/2343582-bambufan-a-vintage-style-fan-that-tells-time#profileId-2562064  <br>
