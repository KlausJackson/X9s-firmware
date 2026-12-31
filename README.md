# X9s handheld: fix the card, add a neon theme

For the cheap "X9s" game and music handheld with an **Actions ATJ2273S** chip, a 480x272 screen and firmware **1.1.10.210728**
(shown in Setting). The apps live on the SD card, so formatting or losing the card breaks the device. This brings them back,
and adds a neon theme and menu.

| Neon menu | Neon Music screen |
|---|---|
| ![Neon menu on the device](docs/photos/neon-menu.jpg) | ![Neon Music screen on the device](docs/photos/neon-music.jpg) |

## Is this your device?

Many different handhelds are sold as "X9", "X9s" or "X9 Pro". This is for the unbranded one from China on
[this product page](https://manuals.plus/ae/1005004241846765). Compare yours with these photos:

**The original menu, with the card error on top:**

<img src="docs/photos/error-original-menu.jpg" alt="Original menu showing Card format not support, Please format it again" width="560">

**The board inside, with the ATJ2273S main chip:**

<img src="docs/photos/board-chips.jpg" alt="Green board with the ATJ2273S chip and an Elpida memory chip" width="420">

- **Menu:** Main Menu, Arcade Game and Classics along the top, with coloured tiles (Theme, Pictures, Music, Recorder, Setting, Browser...)
- **Main chip:** marked **ATJ2273S**, on a green board. This is the surest check. The memory chip next to it may be another brand.
- **Firmware:** 1.1.10.210728, shown in Setting. Other versions have not been tried.

If your main chip is different, do not use these files.

## Is this your problem?

- Music, games or Setting do nothing, or stay on "file opening..."
- "Card format not support, Please format it again"
- You formatted the card, and now the device has a menu but no apps

This only changes the card, so putting your old card back undoes it.

## Install

1. **Back up your card.** Writing an image erases it.
2. Download one image from [Releases](../../releases) and unzip it:

   | File | What you get |
   |---|---|
   | `x9s-stock.zip` | the original apps and look |
   | `x9s-neon.zip` | neon icons, neon Music screen, and the neon menu in place of Ebook |

3. Write the `.img` to a card of 4 GB or more with [Rufus](https://rufus.ie). Check that you picked the right drive.
4. Copy your own games to `game/<system>/` and your music to `music/`. No games are included.
5. Eject the card, put it in the device and switch it on.

The image makes a 3.6 GB card, whatever its real size. For a bigger one, make your own (needs Python):

    python tools/make_card_image.py CARD_FOLDER x9s.img 7000

`CARD_FOLDER` holds what should be on the card, and `7000` is the size in MB. It must fit the real card.

### Already have a working card?

Just copy files onto it, replacing the old ones: first `themes/neon/apps` into `apps`, then the contents of `card-update/apps`
into `apps`. To undo, copy `sdcard/apps` back.

## The neon menu

Open it with the **Ebook** tile. It starts games and Music and comes back afterwards. The first time, it asks you to press each
button so it can learn them. The main menu itself is in the device's internal chip and is not changed.

## Good to know

- Some arcade zips say "Invalid format". Another version of the same game may work.
- The main menu, status bar, pop-ups and launch picture come from the internal chip, so a card cannot change them.
- The neon card has been used on one X9s. These download images have the same apps, but have not been tried on a device yet.

## In this repository

| Path | Content |
|---|---|
| `sdcard/apps` | the original apps |
| `themes/neon` | the theme and its pictures |
| `card-update` | the neon menu and Music screen, ready to copy |
| `menu` | source code of the menu |
| `docs/photos` | photos of the device |
| `tools` | scripts for themes, card images and unpacking firmware programs |
| [`docs/notes.md`](docs/notes.md) | how the device works, and how to build the menu |

The original apps belong to their makers and are here only to repair devices that lost them.
