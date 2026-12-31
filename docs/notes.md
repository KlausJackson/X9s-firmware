# Technical notes

## What is known

- The OS, main menu, pop-ups and launch picture are in the SPI flash chip. The apps (music, emulator, settings...)
  load from the SD card at `/mnt/card/apps/<name>/<name>.app`, with their graphics beside them. Formatting the
  card deletes them. Confirmed by marking the `apps` folder: Setting showed the marker, Music the new icons.
- Firmware shown on the device: 1.1.10.210728. Screen skin used: 480x272.
- The card that works is FAT32 with no partition table (`tools/make_card_image.py`, written with Rufus).
  Earlier "Card format not support" errors on battery stopped with the complete card; cause never identified.
- The original RAR also has `zapps_ch731xx_HD` folders for other boards. This device does not use them. They are
  still on `images/x9s-full-card.img`, because that combination is the one tested.
- `x1mp5b.img` and `x7-system.img` are Allwinner images. Do not use them.
- "Set as startup / wallpaper" is hidden in Pictures. In the published source it writes to the flash chip, so do
  not force it on without a flash backup.

## Games

- Many arcade zips have only their first bytes scrambled. This looks deliberate; do not repair them.
- Working: `mame/dynwar.zip` (16 files), `cps/fatfury2.zip` (`047-*.bin`). "Invalid format": the 42-file `dynwar.zip`.
- The device lists some games itself even when the file is not on the card (Fatal Fury 2, Squirrel Fight).

## Menu app

Opens from the Ebook tile (it replaces `apps/ebook/ebook.app`; the stock one is in `sdcard/apps/ebook`).
Status: works on the device, confirmed (menu, starting games and Music, coming back).

- Libraries must be opened by full path (`/mnt/diska/lib/...`).
- After `enter_foreground_mode()` an app must call `gui_wm_set_focus()` again, or it gets no more buttons.
- `lseek()` offsets are 64-bit here.
- An app that stops answering for some seconds makes the firmware restart the device, so long jobs run in small steps.
- Writes its progress to `apps/ebook/menu_log.txt` on the card. After a freeze, the last line shows how far it got.
- `open()` flags follow the firmware, not the SDK: 0x601 = write/create/empty (photo.app), 0x209 = append.

- Starts other apps the way the stock emulator does: go to background, then message 2001 to `manager.app`.
- The firmware's message numbers differ from the SDK: "active" is 2011 (SDK 2010), "foreground" 2013 (SDK 2012).
- The system calls it makes are identical in the device's own stock apps.
- Button codes are learned on first start and saved to `apps/ebook/menu_keys.bin` on the card.
- It does not show the USB or low-battery pop-ups while it is open.

Build (SDK: https://github.com/insoerfly/atj2273sdk, cloned to `SDK`):

    docker build -t x9s-mips menu
    docker run --rm -v "%cd%/menu:/m:ro" -v "SDK:/s" -v "%cd%/out:/o" -w /m x9s-mips sh build.sh /s/sdk /o

## Making it the main menu

- 24 internal files were copied off the device by name with `tools/backup-trigger/x9s-backup/` (copy that folder to the card root, then open the menu), and match their hashes on the PC.
  The copy is in `x9s-backup/` (not in git: vendor firmware). There is NO copy of the raw 16 MB chip: `/dev/flash` cannot
  be opened from an app.
- Programs in the chip are ELF files with zlib-packed 4 KB pages. `tools/unpack_app.py` unpacks them.
- The stock menu, its picture files and the paths to Music, Video, Ebook... are fixed inside `launcher.app` in the chip.
  Tiles start `/mnt/card/apps/<name>/<name>.app`, which is why replacing `ebook.app` works. Nothing found that starts
  an app from the card by itself at power-on.
- The stock menu saves the tile it was on (`CUR_APP_ID`). Whether that survives power-off is not checked.
- Possible way in, NOT tried: the menu loads `<launcher folder>/<CUR_LCD_THEME>/desktop.so`, and `CUR_LCD_THEME` is a stored
  setting. Pointing it at the card might load a menu from there. If that failed, or the card was missing, the main menu
  would not start, and there is no known way back. Do not try it without a raw chip backup and a tested USB recovery.
- Folders cannot be listed on the device: `/mnt/diska` comes back empty, `/mnt/sdisk` returns junk and then hangs it.
- The backup notes each item in `journal.txt` first, so after a hang and restart it goes on with the next one.

## What a card theme can reach

- App pictures (`.res`), layout and text colours (`.sty`), and the app code itself.
- Not reachable: main menu, status bar, lists, pop-ups (all in flash). Backgrounds come from the wallpaper in flash
  through `get_user_bg_pic()`. `tools/appbg.py` can point an app at a picture in its own `.res` instead.
- `tools/make_music_screen.py` does this for Music's now-playing screen (see `themes/neon/preview/music-playing.png`).
  Works on the device. Lists were left alone: their text is dark and its colour is in flash.
- The status bar is drawn from flash and covers the top of the picture.
- To undo, copy `sdcard/apps/music` over the card.

## Rules

- Do not write to the SPI flash before a full 16 MB backup has been read twice with matching hashes.
