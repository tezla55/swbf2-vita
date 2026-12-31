# Star Wars Battlefront II for PS Vita — 1.0

**A native PS Vita port of the 2005 classic, running on your own copy of the PC game.**

![swbf2-vita banner](images/banner.png)

This is the **1.0** public release of a native port of **Star Wars: Battlefront II (2005)**
on the PS Vita using the data files from **your own copy of the PC game**. The VPK contains no game
content.

This port is built off [GameToast's SWBF2 decompilation.](https://github.com/Gametoast/swbf2decomp)

## What you need

- A PS Vita (or PS TV) with **HENkaku/Ensō** and **VitaShell**.
- **Your own PC copy of Star Wars Battlefront II (2005)** (Steam or GOG).
- Free space on `ux0:` for the PC game's `GameData` folder.

## Install

1. Download `swbf2-vita.vpk` from this repository's **Releases** page and install it with VitaShell.
2. Copy the PC game's `GameData` folder to `ux0:data/swbf2/GameData/`, keeping its layout. The app
   reads `ux0:data/swbf2/GameData/data/_lvl_pc/`.
2a. The PC game files are about 9GB in size, but if you want to save space, leave out the "movies" folder within GameDate/_LVL_/
3. Optional: For console menu movies, copy console videos to ux0:data/swbf2/console_files/. (Instructions below)
4. Launch **Star Wars Battlefront II** from the LiveArea.

## 1.0 Features

- **Fully Native Vita Port**: 1.0 uses GameToast's decompilation effort to port every function from the PC game to the Vita, meaning gameplay and behavior match 1:1 to retail.
- **Console menus**: Menus and interface have been rebuilt from the PC version for a more console-like experience emulating the original SWBF2 console versions.
- **Fully Featured**: Campaign, Instant Action, Galactic Conquest, and Multiplayer are all fully functional, with every PC game mode playable on device.
- **Modding Support**: Since this is a native PC port, mods made for the original PC version are also mostly compatible, including modded maps and units. Some crashes can happen with mods, and performance will vary.
- **Performance**: This port runs at a mostly steady 30fps, usually around native resolution with a dynamic resolution solution for heavier scenes. FPS can dip in foliage heavy or busy environments like Endor.

## Gameplay Trailer

[<img src="https://img.youtube.com/vi/zr_MxnMSnXI/maxresdefault.jpg" width="1280" height="720"
/>](https://www.youtube.com/watch?v=zr_MxnMSnXI)

## Controls

| Input | Action |
| --- | --- |
| Left stick | Move |
| Right stick | Look / aim |
| R | Fire |
| Square | Target lock / Block (Heroes) |
| L | Sprint / Boost |
| Bottom Left Touch Screen | Secondary weapon (grenade, etc.) / Secondary fire (vehicles) |
| Bottom Right Touch Screen | Aim / Zoom |
| Cross | Jump / confirm |
| Circle | Back / Crouch / Roll / Dodge |
| Triangle | Use / enter or exit vehicle / Switch unit |
| Left D-pad | Switch secondary weapon |
| Right D-pad | Switch primary weapon / Switch vehicle seat |
| Down D-pad | Reload |
| Up D-pad | Follow command |
| Start | Pause |
| Select | Map / Objectives |

## Internet multiplayer (1.1.0)
Multiplayer > Internet lists the online games of the PC version (Steam/GOG) and joins them. Hosting works over LAN only for now. The Vita needs to be linked once, with a PC that has the Steam version of the game:

1. On the Vita, open Multiplayer > Internet and stay on that page. The Vita and the PC must be on the same home network.
2. On the PC, open Steam and run [`swbf2-link.exe`](port/online/pc/swbf2-link.exe) (on that page, press the download button). It can be in any folder.
3. When both screens show the same code, press Enter on the PC.

The tool asks for no password. It gets the login through Steam and sends it to your Vita encrypted. The login is stored in `ux0:data/swbf2/gog_login.txt`: do not share that file. You cannot join a game hosted with the same account that your Vita uses. If the tool does not find the Vita, type F to save the file and copy it there yourself.

`swbf2-link.exe` is built from `port/online/pc` with `mk_link.sh` (needs MinGW-w64).

### Optional console files
Options > Game Options > Menu background has options for a static menu background, PC videos menu background, Console menu video background. The Console option can be used when at least one of these files is in `ux0:data/swbf2/console_files/`. The game does not create that folder and does not need it: make it yourself and use files from your own copy of the console version or the Classic Collection.

- Main menu movies: `shell_main1.bik`, `shell_main2.bik`
- Movies of the other menus: `shell_suball1.bik`, `shell_suball2.bik`, `shell_subimp1.bik`, `shell_subimp2.bik`, `shell_subrep1.bik`, `shell_subrep2.bik`, `shell_subcis1.bik`, `shell_subcis2.bik`
- Instant Action picture: `iface_instant_action_wide.tga` or `iface_instant_action.tga` (24 or 32 bit)

The movies must be Bink 1. The ones in the Classic Collection are Bink 2, so they have to be converted once on a Windows PC:

1. Open `port/tools/console_files_extractor.html` in a browser and choose `shell.mvs` and `shell.lvl` from the Classic Collection (`Battle/data2/_lvl_common`, the first one in `movies`). It gives you the ten movies (`.bk2`) and the picture (`.tga`, ready to use). Nothing leaves your computer.
2. Install the free RAD Video Tools from radgametools.com, choose a movie and press "Bink it!". If it asks to treat the files as a sequence, answer No.
3. Set File format to Bink 1, add a Scale filter of 800 x 408 and turn off Compress audio. Keep the name, with the number, and `.bik` at the end. Press Bink.
4. Copy the ten `.bik` files and the picture to `ux0:data/swbf2/console_files/`.

## AI Disclaimer
This mod was made with the assistance of Claude. That being said, every build was tested on real Vita hardware by humans. Build features were implemented with humans in the loop reviewing, testing, and pushing back. 

## Source and license

This build is **GPL-3.0**. The corresponding source is at
[tezla55/swbf2-vita](https://github.com/tezla55/swbf2-vita); if you redistribute this VPK, you must
also make the source available under the GPL.

Star Wars Battlefront II and all of its content are the property of their respective owners. This
project is not affiliated with or endorsed by Lucasfilm, Disney, EA, Pandemic or LucasArts. The VPK
contains no game data; it bundles the LiveArea art, Sony's shader compiler and the Zeroes fonts for
convenience.

## Credits

- **Port, engine, and tools:** tezla55.
- **Development Assistance and QA** firepetapack.
- **[swbf2decomp](https://github.com/S1thK3nny/BF2GameExt):** Gametoast and contributors.
- **[LibSWBF2](https://github.com/Ben1138/LibSWBF2):** Ben1138 and contributors.
- **[vitaGL](https://github.com/Rinnegatamante/vitaGL):** Rinnegatamante and contributors.
- **[BF2GameExt](https://github.com/S1thK3nny/BF2GameExt):** S1thK3nny
- **[SWBF2Pheonix](https://github.com/Ben1138/SWBF2Phoenix):** (used for documentation) Ben1138
- **[openbf](https://github.com/sprucey149/openbf):** (used for documentation) sprucey149
- **Lua 5.0:** Lua.org, with the SWBF2 bytecode patches.
- **FFmpeg / Bink:** the FFmpeg project and RAD Game Tools.
