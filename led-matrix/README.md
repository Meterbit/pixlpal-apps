# Drive LED Matrix from your computer

LED Matrix is a built-in app on Pixlpal L2 (firmware v0.0.17 or newer). While it is open, Pixlpal shows whatever
pictures it is sent over your network, so a program on your computer can use the whole screen live. These scripts
show how. They run on your computer, not on Pixlpal, and nothing needs installing on the display.

| Script | What it does | Needs |
|---|---|---|
| [`stripe.py`](stripe.py) | The smallest sender: an orange stripe sweeping across the screen, about 30 lines | Python 3 |
| [`pixlpal_pc_monitor.py`](pixlpal_pc_monitor.py) | PC Monitor: your computer's CPU, memory, disk, network, busiest apps, NVIDIA graphics card or battery | Python 3.8+, `pip install psutil` |

![PC Monitor on Pixlpal L2](pc_monitor.webp)

## Running them

1. Open **LED Matrix** on Pixlpal. Its address is on the app's page in the Pixlpal phone app, and a click of the knob
   shows it on Pixlpal too.
2. Run a script with that address:

   ```
   python3 stripe.py                                  # put the address in the script first
   pip install psutil
   python3 pixlpal_pc_monitor.py 192.168.1.50
   ```

   Ctrl+C stops PC Monitor and clears the screen.

No Pixlpal at hand? `python3 pixlpal_pc_monitor.py --demo --png preview.png` saves a picture with sample values.

## How it works

- **The picture.** 256 × 128 dots, 3 bytes each (red, green, blue), row by row from the top left: 98,304 bytes.
- **DDP** (UDP port 4048). Each packet is a 10-byte header and up to 1,440 bytes of the picture:

  | Byte | Value |
  |---|---|
  | 0 | `0x40`, or `0x41` on the last packet of a picture ("push": show it now) |
  | 1 | sequence number (0 to 15, or 0 for none) |
  | 2 | `0x0B`: RGB, 8 bits a colour (`0x1B` for RGBW, 4 bytes a dot) |
  | 3 | `0x01`: the display |
  | 4 to 7 | where in the picture this data starts, in bytes (big-endian) |
  | 8 to 9 | how many bytes follow (big-endian) |

  Without a push, Pixlpal shows the picture 25 ms after its last packet.
- **Art-Net** (UDP port 6454) works too: 170 dots a universe, starting at the universe set on the phone, shown on
  ArtSync. Lighting software such as xLights, Jinx!, Resolume and LedFx can use either.
- When pictures stop coming, the last one stays for the time set on the phone page.

The pictures travel only on your own network. Anyone on that network can send to LED Matrix while it is open, the same
as with any network LED controller.

## Licence

MIT, as the rest of the developer kit ([LICENSE](../LICENSE)). Change them, share them, build on them.
