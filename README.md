<p align="center"><img src="screenshots/banner.webp" alt="SuperHiredGuns: a fight in the first person, a ball of fire flies past a walking droid"></p>

<h3 align="center">Four mercenaries, four real 3D views: the Amiga classic of 1993, set free</h3>

<p align="center"><a href="https://github.com/olivergrosche/superhiredguns-port/releases/latest"><img src="screenshots/get-windows.png" width="132" alt="Download for Windows"></a> <a href="https://github.com/olivergrosche/superhiredguns-port/releases/latest"><img src="screenshots/get-linux.png" width="132" alt="Download for Linux"></a> <a href="https://github.com/olivergrosche/superhiredguns-port/releases/latest"><img src="screenshots/get-mac.png" width="132" alt="Download for Mac"></a> <a href="https://github.com/olivergrosche/superhiredguns-port/releases/latest"><img src="screenshots/get-android.png" width="132" alt="Download for Android"></a></p>

<p align="center">Download the latest version. Free and open source. No game files are included: you need <a href="#you-need-the-original-game">your own copy of Hired Guns for the Amiga</a>.</p>

**Hired Guns** (DMA Design / Psygnosis, 1993) showed four characters at once, each in a window of its own, drawn from fixed pictures, one step and one quarter turn at a time.
SuperHiredGuns makes every one of these windows a free 3D view. Same places, same graphics, same rules, same sounds, but you walk, look and aim as in a modern shooter.

<p align="center"><img src="screenshots/fight.webp" width="800" alt="Moving picture: fights in a forest, in a flooded hall and on a chequered floor"></p>

## What you get

<table>
<tr><td><b>A real 3D view</b></td><td>Walk, look and aim freely, with mouse and keyboard, controller or fingers. Four equal views as on the Amiga, one large and three small ones, or full screen, with or without the small ones.</td></tr>
<tr><td><b>Co-op for four</b></td><td>On one machine, over the home network, or across the internet with a six-digit code, in any mix of Windows, Linux, Mac and Android. Plug in a controller in the middle of a mission and take over a free character.</td></tr>
<tr><td><b>The whole game</b></td><td>Campaign, short action games and training, all 41 maps, saved games at any point.</td></tr>
<tr><td><b>New maps without end</b></td><td>The <a href="#the-map-builder">Map Builder</a> makes missions from sliders and dice, at 15 kinds of places. A code of ten characters is the whole map: pass it on, and others play the same one.</td></tr>
<tr><td><b>A team that thinks</b></td><td>Companions follow, defend and heal themselves, and take your orders.</td></tr>
<tr><td><b>Checked against the original</b></td><td>Monsters, explosions, powers and sound ran side by side with the original program, step by step: no difference.</td></tr>
<tr><td><b>The sound of the Amiga</b></td><td>A model of its sound chip plays the original music and effects, as an Amiga 500 or 1200.</td></tr>
<tr><td><b>Light, water, particles</b></td><td>Modern effects on the old graphics, bullet holes and soot included. You can switch them off, and on slow graphics chips the picture gets a little coarser by itself to stay smooth.</td></tr>
<tr><td><b>English and German</b></td><td>Change at any time, the original texts too.</td></tr>
</table>

## Then and now

Above, the drawing code of 1993 at work (without the sky, which the game painted separately). Below, the same spot in SuperHiredGuns, and from there you can simply walk on.

<p align="center"><img src="screenshots/then-and-now.webp" alt="Three places, above drawn by the original program, below by SuperHiredGuns"></p>

## Play it together

Player 1 opens the game, the others join from their own machine, at home or across the internet, or with a controller on the same one. Everybody picks their own mercenaries and keeps them through the whole campaign, with everything they carry.

<p align="center"><img src="screenshots/together.webp" alt="Four players on one PC screen; the same game with touch controls on a tablet and a phone"></p>

<p align="center"><sub>Four players on a PC, and the touch controls on tablet and phone. The buttons can be moved to wherever your thumbs are.</sub></p>

## The Map Builder

*Start a new game*, *Map Builder*: choose a setting and a place, from the ranger post in the woods to the freight depot in the spaceport, set size, levels, water, monsters, puzzles and equipment, and roll the dice. Every place has a building plan of its own; the dice decide how it turns out this time.
The way out is blocked, and you have to find what opens it.

<p align="center"><img src="screenshots/map-builder.webp" alt="Six built maps: a stepped temple, a moated fort, an island with a cabin, a fortress, a bone crypt and a dockyard"></p>

<p align="center"><img src="screenshots/map-builder-menu.png" width="640" alt="The page of the Map Builder: eight sliders, the code of the map and a view from above"></p>

Each map has a code, for example `D9NF2-G7XJ3`. Type it in on any machine with the same version and you get exactly this map. You can save the maps you like in a list, saved games work as everywhere, and in a network game everybody gets the map from player 1.
This is new; the original had nothing like it. The maps use the graphics of your own copy of the game.

## Give orders

In the original, characters that nobody controls do not defend themselves. Here your companions fight back, reload and heal on their own, and do what you tell them. Hold a button for the order wheel: go there, attack, collect, heal, hold your fire, stay, come to me.

<p align="center"><img src="screenshots/orders.webp" width="800" alt="Moving picture: the order wheel sends a companion ahead, then the team attacks"></p>

## All 25 guns, in your hands

On the Amiga you knew your gun from a small picture in the inventory. Now you hold it, from the sniper rifle to the flamethrower. And yes, the banana is loaded.

<p align="center"><img src="screenshots/guns.webp" alt="All 25 guns of the game, each at the moment of a shot"></p>

## How close is it to the original?

It is a program of its own, written from scratch, not an emulator. To get the rules right, the original program runs in a 68000 emulator next to the new one, and both must come to the same result after every step:

| Compared | Steps | Differences |
|---|---:|:---:|
| Monsters: moving, hunting, biting, fleeing, hatching | 6,985,939 states | **0** |
| Fireballs | 207,861 | **0** |
| Grenades, with everything they hit | 931 | **0** |
| Sentries, mines, falls, psionic powers, pushing and pulling crates | 246 runs | **0** |
| Music, all 11 tunes | 443,841 register values | **0** |
| Sound effects | 192 | **0** |

The tests are part of the source. For the comparison the port even repeats bugs of the original; in the game they are gone. What is different on purpose is listed [below](#what-differs-from-the-original).

## More pictures

<table>
<tr><td><img src="screenshots/four-views.png" alt="Four views"></td><td><img src="screenshots/one-large.png" alt="One large view and three small ones"></td></tr>
<tr><td><img src="screenshots/forest.png" alt="In the forest"></td><td><img src="screenshots/world-map.png" alt="The map of the campaign"></td></tr>
<tr><td><img src="screenshots/only-one.png" alt="Full screen with only your own character, without the small views"></td><td><img src="screenshots/internet-code.png" alt="Who is playing? Player 1 has an internet code for the others"></td></tr>
</table>

## You need the original game

No game files are included. You need your own copy of **Hired Guns for the Amiga (OCS/ECS version)**, in one of these forms:

* the images of the **five disks** (`.adf`), loose or zipped
* the **folder of the game installed on a hard disk** (with `Hired Guns`, `Maps`, `Game`, `Styles` ...), also as a ZIP

Only this version of 1993 has been tested, not the unfinished one for the CD32.

## Install

Get the package for your system from the [latest release](https://github.com/olivergrosche/superhiredguns-port/releases/latest).
This is what the first start looks like on every system. You only see it once.

<p align="center"><img src="screenshots/first-start.webp" width="720" alt="The page of the first start: choose your files or drop them on the window"></p>

<details>
<summary><b>Windows</b></summary>

Unpack the ZIP into a folder of your own and start `SuperHiredGuns.exe`. At the first start it asks for your files: choose them or drop them on the window. If a disk is missing or damaged, it says which one. The files are copied once, into the folder `daten` next to the program.
If the files are already next to the program, it finds them by itself. Windows may warn at the first start, because the program is not signed (*More info*, *Run anyway*).
Needs a graphics card with OpenGL 3.3.

</details>
<details>
<summary><b>Linux</b></summary>

For x86-64 with glibc 2.34 or newer (Ubuntu 22.04, Debian 12, SteamOS 3 and others). Unpack the archive into a folder of your own, start `SuperHiredGuns` and choose your files or drop them on the window. The game uses the file dialog of your desktop (portal or `zenity`).
If there is none, drop the files on the window or put the disk images next to the program. If that folder cannot be written to, everything goes to `~/.local/share/SuperHiredGuns`.

</details>
<details>
<summary><b>Mac</b></summary>

macOS 11 or newer, Apple and Intel. Unpack the ZIP, put `SuperHiredGuns.app` where you like, start it and choose your files or drop them on the window. The app is not notarised, so macOS refuses the first start; allow it under *System Settings*, *Privacy & Security*, *Open Anyway*.
Game files, saved games and settings are in `~/Library/Application Support/SuperHiredGuns`.

**To play together, the app must be allowed into your network.** macOS asks when you first open or look for a network game: choose *Allow*. If it did not ask, or you said no, switch SuperHiredGuns on under *System Settings*, *Privacy & Security*, *Local Network*.

</details>
<details>
<summary><b>Android</b></summary>

Android 8 or newer, 64 bit; tested on 12, 16 and 17. Install the APK and copy your files into `Download` or `Documents`. The app asks for access to your files, finds the game, and copies it once. If a disk is missing or damaged, it says which one. You can revoke that access afterwards.

</details>

## Network game, step by step

One machine runs the game. Player 1 starts a new game there, chooses how many are playing and opens the network on the page *Who is playing?* (Y on the controller, the space bar, or a tap). The other players join with a controller on the same machine, or from their own machine with *Start a new game*, *Join a network game*; an open game in the local network appears in the list, or type the address of the first machine.

**Across the internet** it works with a code: on *Who is playing?* player 1 gets six digits (X on the controller, the backspace key, or a tap on *Over the internet too*) and tells them to the others, by phone for example. They choose *Start a new game*, *Join a network game*, *Join with an internet code* and type them in. Nothing has to be set up in a router. You get a new code each time. It works until everybody has arrived, and again when somebody has left.

Then everybody picks their own characters, wherever they are. The map, the briefing and the results are shown on all screens; player 1 decides where to go.

A mission that is already running can be opened too: pause, *Who plays whom?*, network. Whoever joins then gets a free character. Everybody keeps their character through the whole campaign, with everything it carries. Saved games are kept on the first machine.

Everybody needs the same version of the port and their own copy of the game. The first machine must let the others in, so allow it when the firewall asks (TCP and UDP port 28771). On a Mac, also allow the app to find devices in the local network, otherwise the machines never see each other. Only machines in your home network can join this way; everybody else needs the code. There is no encryption, and at home no password, so only play with people you trust.

With a code the machines talk to each other directly, by UDP. Some mobile and company networks do not allow that. The game then says *No direct connection possible*, and so far there is no way around it. Keep the screens on: a phone or tablet that falls asleep loses the connection. After a lost connection, or when somebody changes from Wi-Fi to mobile data, join again with the same code.

### What the internet code sends

Only when you ask for a code or type one in, the game contacts a small web script at `shg.superseven.io`, run by the maker of this port. It gets the internet and home network addresses of your machine and the version of the game. The players with the same code get your internet address. The address of your machine in the home network only goes to players whose game reports the same internet address as yours, which normally means that they use the same connection. That is how the machines find each other. Player 1's data is deleted when the game is closed for others. If the connection simply breaks off, it is deleted after two minutes at the earliest, as soon as anybody contacts the server again. The data of those who join is deleted after about 20 seconds.
To find out its own internet address, the game also asks public servers made for that (STUN: sipgate, Nextcloud, Cloudflare), which see that address too. The game itself never runs through any of these servers. The other players can see your internet address, as in any direct connection. More at [shg.superseven.io](https://shg.superseven.io/). If you only play in your home network, nobody outside is contacted.

## Controls

| | Controller | Mouse and keyboard | Touch |
|---|---|---|---|
| walk, look | sticks | `W A S D`, mouse | push on the left, swipe on the right |
| shoot, use | RT | left button | tap on the right (with four equal views: into your own view); keep the finger there to keep firing |
| reload | LT or X | right button, `R` | RELOAD |
| pick up, switch, push | A | `E` | ACTION |
| change weapon (grenades after the last gun) | D-pad left, right | wheel | WEAPON |
| bag, map, stats | Y, BACK | `I`, `M`, `C` | BAG, MAP |
| change character | LB, RB | `1` to `4` | tap the small view |
| team follows or waits, order wheel | B, hold B | `F`, hold `F` | TEAM, hold TEAM |
| layout | press left stick | `Tab` | VIEW |
| pause, save | START | `Esc` | PAUSE |

Everything else is in the game: `F1`, or START and *Controls*. The touch buttons can be moved (*Options*, *Touch buttons*).

## What differs from the original

Free movement and free aiming; companions think for themselves and come up for air in time; you can surface and climb out of deep water; the Map Builder; poison wears off after a while; bullet holes and soot; changing weapons also goes through your grenades. Your shots do not hurt your own team unless you switch
*Friendly fire* on. Out of the box, falls are milder than in the original: one block down is free, two cost 10 % of full health, three 25 %, four 50 %, and from five on they are deadly, the same for every character (option *Damage from falls*: *As in the original*, *Modern, from two blocks up*, *None*). Water wears out equipment half as much as in the original (option *Water damage to equipment*: *As in the original*, *Half as much*, *None*). The sound of water stops for a character who died in it. Monsters can be made easier in the options.

<details>
<summary><b>Building it yourself</b></summary>

Windows and Android are built in Git Bash under Windows.

* `bash port/build.sh`: Windows program in `port/build-win` (MSYS2 UCRT64 with gcc, SDL2 and zlib; Python 3)
* `bash port/android/build-apk.sh`: Android app in `port/android/out` (Android SDK 35, NDK 29.0.14206865, JDK 17; no Gradle). The first build makes a signing key of your own.
* `SDL3=<source of SDL 3.4> bash port/mac/build.sh`: Mac app in `port/build-mac`, on a Mac with the Command Line Tools; nothing else is needed
* `SDL3=<source of SDL 3.4> LINUXH=<headers> ZLIB=<source of zlib> bash port/linux/build.sh`: Linux program in `port/build-linux`, with gcc; see the top of the script
* `bash port/tests/build.sh`: comparison with the original code; needs [Musashi](https://github.com/kstenerud/Musashi) (`MUSASHI=<folder>`) and the installed game in `orig/hd`

The internet code needs a web server that introduces the players. The packages here use `https://shg.superseven.io/`; your own build has no such server and leaves the menu entries out, unless you name one: `HG_MEET=https://your.server/folder/` before the build. The script for it is `port/web/index.php` (PHP 7.2 or newer, no database). Its folder `daten` must not be reachable from outside: Apache sees to that by the `.htaccess` the script writes, other web servers need a rule. `port/tests/webtest.py` checks it.

Comments in the code are English; names of test switches and some tools are German. Where a comment names a file in `docs/`, it means working notes that are not part of this repository.

</details>

## How it was made

Made by olivergrosche with **Claude (Anthropic) as an AI assistant**: the reverse engineering, the code and the documentation were written
largely by the AI, directed and play-tested by the owner. The first-person gun pictures were made with an image model, see [THIRD-PARTY.md](THIRD-PARTY.md).

## License

The code is under the MIT License, see [LICENSE](LICENSE). Libraries, and how the gun pictures were made, are listed in [THIRD-PARTY.md](THIRD-PARTY.md).
