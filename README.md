# wifiAuraDetector
A little ESP32 + OLED gadget that visualizes the invisible WiFi signals around you in real time.

WiFi Aura turns nearby access points into a living animation: pulsing concentric waves ripple out from
the center based on the strongest signal nearby, while each detected network gets
its own orbiting dot — the closer to the center, the stronger the signal.

Walk around your home or office and watch the "aura" shift and breathe as you
move through stronger and weaker WiFi zones. It's not a serious networking tool —
just a fun way to make an invisible, everyday phenomenon visible.

## Hardware
- Generic ESP32 dev board
- I2C OLED display (SSD1306, 128x64)
