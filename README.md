# X9s (Actions ATJ2273S) recovery and customization

## Findings

- The OS boots from the SPI flash chip on the board. The built-in apps (music, emulator, settings...)
  are loaded from the SD card at `/mnt/card/apps/<name>/<name>.app`. Formatting the card deletes them.
- `x7 handheld system files.rar` is for the right platform: its apps are MIPS binaries whose build paths
  name `ATJ2273S/ch73168_nor_card` (some `ATJ2273B/ch73170_nor_card`), for a 480x272 screen.
- `x1mp5b.img` and `x7-system.img` are NOT for this device. Both contain Allwinner boot code
  (`eGON.BT0` at 0x2004). Do not use them.
- The Photo app has "Set as startup", "Set as Shutdown" and "Set as Desktop" menu entries.
  Not yet tested on the device.

## Card test

1. Back up anything on the 8GB card. Format it FAT32 with one MBR partition.
2. Copy the CONTENTS of `sdcard/` to the card root, so that `apps` is at the top level (`X:\apps\...`).
3. Put your own ROMs in `game/<system>/` and MP3s in `music/`.
4. Eject safely, power the device off, insert the card, power on.

`sdcard/` contains no games. `apps/game_launcher/` is empty for the same reason.

## Rules

- Do not write to the SPI flash before a full 16 MB backup has been read twice with matching hashes.

## References

- https://github.com/insoerfly/atj2273sdk - SDK and notes for the MP5 X7 (ATJ2273S, board CH73168C_V6)
- https://github.com/ilyakurdyukov/actions_flash - USB dumper for related Actions chips (ATJ2127/2157);
  ATJ2273S support is unverified
