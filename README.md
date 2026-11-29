# Star Wars Battlefront II for PS Vita — Beta 2

**A native PS Vita port of the 2005 classic, running on your own copy of the PC game.**

![swbf2-vita banner](images/banner.png)

This is the **second** public beta release of a custom built port of **Star Wars: Battlefront II (2005)**
on the PS Vita using the data files from **your own copy of the PC game**. The VPK contains no game
content.

This is still a **beta**: every retail map and mode is now playable, but expect rough edges, some graphical glitches, incomplete mechanics, and some performance dips.

## What you need

- A PS Vita (or PS TV) with **HENkaku/Ensō** and **VitaShell**.
- **Your own PC copy of Star Wars Battlefront II (2005)** (Steam or GOG).
- Free space on `ux0:` for the PC game's `GameData` folder.

## Install

1. Download `swbf2-vita.vpk` from this repository's **Releases** page and install it with VitaShell.
2. Copy the PC game's `GameData` folder to `ux0:data/swbf2/GameData/`, keeping its layout. The app
   reads `ux0:data/swbf2/GameData/data/_lvl_pc/`.
3. *Optional, for the console-style menu frames:* from the official **Battlefront II Mod Tools**,
   copy `BF2_ModTools/data/Common/interface/` to
   `ux0:data/swbf2/BF2_ModTools/data/Common/interface/`. Without it the menus use the PC frames.
4. Launch **Star Wars Battlefront II** from the LiveArea.

## What's new in Beta 2

- Space battles: All space maps are now playable in Assault, with dogfights, capital ship boarding, capital ship systems destruction, and is playable in both Instant Action and...
- Galactic Conquest: Works well from initial implementation, but a full playthrough has not been tested.
- Heroes: Heroes and villains are now playable across all modes in Instant Action, including Hero Assault on Mos Eisley. You can also buy the Leader bonus in Galactic Conquest and use them there, too. They're mostly functional, but some abilities may not work as intended. Also no cloth physics yet, so Jedi/Sith robes aren't visible yet.
- Hunt: Hunt is available across the retail modes including Hoth, Geonosis, Endor, and Mos Eisley. I've really only tested Hoth, so YMMV on the other maps.
- CTF: 1-Flag and 2-Flag CTF are here as well. This one was also a last minute addition so expect some bugs. The flag model, for instance, doesn't look correct right now.
- Controls and sensitivity: Aim settings have been adjusted, and gyro aim has also been added when zooming/scoped. Control options have been added to the settings menu.

### Not in this beta

Multiplayer, modding support, and full campaign. You can try out the campaign by enabling it in **Debug Options**, but a number of objectives are impossible to complete, making the campaign broken.

## Screenshots

![Geonosis](images/Geonosis.jpg)

*Geonosis*

![Hoth](images/Hoth.jpg)

*Hoth*

## Gameplay Demo of Beta 1

[<img src="https://img.youtube.com/vi/oAci8LxzTC0/maxresdefault.jpg" width="1280" height="720"
/>](https://www.youtube.com/embed/oAci8LxzTC0)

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
| Circle | Back |
| Triangle | Use / enter or exit vehicle |
| Left D-pad | Switch secondary weapon |
| Right D-pad | Switch primary weapon / Switch vehicle seat |
| Down D-pad | Reload |
| Up D-pad | Follow command |
| Start | Pause |
| Select | Map / Objectives |

## Options

**Pause → Debug Options** has the performance settings:

- **FPS Cap** — 30 by default (steadier); turn it off to run uncapped.
- **Anti-Aliasing** — MSAA and FXAA combinations (MSAA changes apply after a restart).
- **Light / Shadows** — baked or ported lighting, blob or real-time unit shadows.

## Performance

Runs at a **stable 30 fps on most maps** on real hardware. A dynamic-resolution system drops to
**0.80** on a few foliage-heavy maps (Yavin 4, Kashyyyk, Endor) to hold the frame rate. Expect dips
when a lot of foliage is on screen.

## Known issues

- The main menu is functional but not a full recreation of the console front end; it uses the
  game's campaign cutscenes in place of the retail menu movie.
- Some AI units can get stuck in matches. AI behaviour is mostly implemented but has some bugs.
- Some unit abilities may not behave 1:1 with retail
- Some effects are missing and some distant scenery can differ
  from the console.
- No multiplayer, campaign, or modding yet
- Riders in turrets and vehicles don't tilt with their aim.

## Reporting a bug

Press **L + R + SELECT** in a match to save a snapshot of every unit's state
(`ux0:data/swbf2/blackbox/bb_NNN.txt`), then send it with `ux0:data/swbf2/swbf2render.log`, a short
description and, if you can, a screenshot.

## AI Disclaimer
This mod was made with the assistance of Claude. That being said, every build was tested by a real human being with real Vita hardware. Build features were implemented with a human in the loop reviewing, testing, and pushing back. Assisted by documentation and tools including [LibSWBF2](https://github.com/Ben1138/LibSWBF2) and [BF2GameExt](https://github.com/S1thK3nny/BF2GameExt) (see credits below).

## Enjoying the port?
Feel free to [buy me a coffee :)](https://buymeacoffee.com/drtezla)

## Source and license

This build is **GPL-3.0**. The corresponding source is at
[tezla55/swbf2-vita](https://github.com/tezla55/swbf2-vita); if you redistribute this VPK, you must
also make the source available under the GPL.

Star Wars Battlefront II and all of its content are the property of their respective owners. This
project is not affiliated with or endorsed by Lucasfilm, Disney, EA, Pandemic or LucasArts. The VPK
contains no game data; it bundles the LiveArea art, Sony's shader compiler and the Zeroes fonts for
convenience.

## Credits

- **Port, engine and tools:** tezla55.
- **[LibSWBF2](https://github.com/Ben1138/LibSWBF2):** Ben1138 and contributors.
- **[vitaGL](https://github.com/Rinnegatamante/vitaGL):** Rinnegatamante and contributors.
- **[BF2GameExt](https://github.com/S1thK3nny/BF2GameExt):** S1thK3nny
- **[swbf2decomp](https://github.com/S1thK3nny/BF2GameExt):** Gametoast and contributors.
- **[SWBF2Pheonix](https://github.com/Ben1138/SWBF2Phoenix):** (used for documentation) Ben1138
- **[openbf](https://github.com/sprucey149/openbf):** (used for documentation) sprucey149
- **Lua 5.0:** Lua.org, with the SWBF2 bytecode patches.
- **FFmpeg / Bink:** the FFmpeg project and RAD Game Tools.
