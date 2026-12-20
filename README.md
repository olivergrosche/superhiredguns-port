# SuperHiredGuns

An unofficial port of **Hired Guns** (DMA Design / Psygnosis, Amiga, 1993) for **Windows, Linux, macOS and Android**, with a real 3D view.

The original shows four characters at the same time, each in a window of its own, drawn from fixed pictures, one step and a quarter turn at a time. Here every one
of these windows is a free 3D view: walk, look and aim as in a modern shooter, in the same places, with the same graphics, rules and sounds.

![Full screen](screenshots/fight.png)

| | |
|---|---|
| ![Four views](screenshots/four-views.png) | ![One large view](screenshots/one-large.png) |
| ![Forest](screenshots/forest.png) | ![World map](screenshots/world-map.png) |

* **The whole game:** campaign, short action games and training, all 41 maps, saved games at any point.
* **One to four players**, on one machine or over the network, in any mix of Windows, Linux, Mac and Android. Controllers can be plugged in during a mission and take over a free character.
* **Three layouts:** four equal views as on the Amiga, one large and three small ones, or full screen.
* **Companions** that follow, defend and heal themselves, and take orders.
* **The original rules.** Monsters, psionic powers, mines, sentries, explosions and crates were checked step by step against the original program running in a 68000 emulator.
* **The original sound.** Music and effects go through a model of the Amiga's sound chip (Amiga 500 or 1200).
* Guns in first person, light, water and particles. The modern effects can be switched off. On slow graphics chips the picture gets a little coarser by itself, until you choose the pixel size in the options.
* English and German.

## You need the original game

No game files are included. You need your own copy of **Hired Guns for the Amiga (OCS/ECS version)**, in one of these forms:

* the images of the **five disks** (`.adf`), loose or zipped
* the **folder of the game installed on a hard disk** (with `Hired Guns`, `Maps`, `Game`, `Styles` ...), also as a ZIP

Only this version of 1993 has been tested, not the unfinished one for the CD32.

**Windows:** unpack the ZIP into a folder of your own and start `SuperHiredGuns.exe`. It asks for your files once and copies them into the folder `daten` next to the program.
Files that already lie next to the program are found without asking. Windows may warn at the first start, because the program is not signed (*More info*, *Run anyway*).
Needs a graphics card with OpenGL 3.3.

**Android** (8 or newer, 64 bit; the package follows in one of the next releases, until then build it yourself, see below): install the APK and copy your files into `Download` or `Documents`. The app asks for access to your files, finds the game, and copies it once. You can take the access away again afterwards.

**Linux** (x86-64, glibc 2.34 or newer: Ubuntu 22.04, Debian 12, SteamOS 3 ...): unpack the archive into a folder of your own, start `SuperHiredGuns` and choose your files. The file dialog is the one of your desktop (portal or `zenity`);
without one, just put the disk images next to the program. If that folder cannot be written to, everything goes to `~/.local/share/SuperHiredGuns`.

**macOS** (11 or newer, Apple and Intel): unpack the ZIP, put `SuperHiredGuns.app` where you like, start it and choose your files. The app is not notarised, so macOS refuses the first start; allow it under *System Settings*, *Privacy & Security*, *Open Anyway*.
Game files, saved games and settings are in `~/Library/Application Support/SuperHiredGuns`.

## Playing over the network

One machine computes the game. Player 1 starts a new game there, chooses how many are playing and opens the network on the page *Who is playing?* (Y on the controller, the space bar, or a tap). Further players sign on there with a controller on the same machine, or from their own machine with *Start a new game*, *Join a network game*; an open game in the local network appears in the list, or type the address of the first machine.
Then everybody picks his or her own characters, wherever he or she sits. The map, the briefing and the results are shown on all screens; player 1 decides where to go.

A mission that is already running can be opened too: pause, *Who plays whom?*, network. Whoever joins then gets a free character. Everybody keeps the character, with everything it carries, through the whole campaign. Saved games are kept on the first machine.

Everybody needs the same version of the port and his or her own copy of the game. The first machine must let others in: say yes when its firewall asks (TCP and UDP port 28771). It is made for the network at home. Across the internet, TCP port 28771 would have to be forwarded to it in your router; this has not been tried yet. There is no password and no encryption, so only open your game to people you trust.

## Controls

| | Controller | Mouse and keyboard | Touch |
|---|---|---|---|
| walk, look | sticks | `W A S D`, mouse | push on the left, swipe on the right |
| shoot, use | RT | left button | tap; keep the finger down to keep firing |
| reload | LT or X | right button, `R` | RELOAD |
| pick up, switch, push | A | `E` | ACTION |
| change weapon | D-pad left, right | wheel | WEAPON |
| bag, map, stats | Y, BACK | `I`, `M`, `C` | BAG, MAP |
| change character | LB, RB | `1` to `4` | tap the small view |
| team follows or waits, order wheel | B, hold B | `F`, hold `F` | TEAM, hold TEAM |
| layout | press left stick | `Tab` | VIEW |
| pause, save | START | `Esc` | PAUSE |

Everything else is in the game: `F1`, or START and *Controls*. The touch buttons can be moved (*Options*, *Touch buttons*).

## What differs from the original

Free movement and free aiming; companions think for themselves; surfacing and climbing out of deep water; poison ends after a while. Your shots do not hurt your own team, unless you switch
*Friendly fire* on. Monsters can be made easier in the options.

## Building

Windows and Android are built in Git Bash under Windows.

* `bash port/build.sh`: Windows program in `port/build-win` (MSYS2 UCRT64 with gcc, SDL2 and zlib; Python 3)
* `bash port/android/build-apk.sh`: Android app in `port/android/out` (Android SDK 35, NDK 29.0.14206865, JDK 17; no Gradle). The first build makes a signing key of your own.
* `SDL3=<source of SDL 3.4> bash port/mac/build.sh`: Mac app in `port/build-mac`, on a Mac with the Command Line Tools; nothing else is needed
* `SDL3=<source of SDL 3.4> LINUXH=<headers> ZLIB=<source of zlib> bash port/linux/build.sh`: Linux program in `port/build-linux`, with gcc; see the top of the script
* `bash port/tests/build.sh`: comparison with the original code; needs [Musashi](https://github.com/kstenerud/Musashi) (`MUSASHI=<folder>`) and the installed game in `orig/hd`

Comments in the code are English; names of test switches and some tools are German.

## License

The code is under the MIT License, see [LICENSE](LICENSE). Libraries, and how the gun pictures were made, are listed in [THIRD-PARTY.md](THIRD-PARTY.md).
