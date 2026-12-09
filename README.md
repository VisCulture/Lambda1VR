# Lambda1VR Teleport Comfort Version (unofficial)

This is an **unofficial fork** of [Lambda1VR](https://github.com/Team-Beef-Studios/Lambda1VR) by Team Beef Studios, maintained by [VisCulture](https://github.com/VisCulture). It adds comfort-first movement for players who get motion sick or play seated or lying down.

It is **not** made, endorsed or supported by Team Beef Studios, the Xash3D / FWGS team or Valve. Please don't report problems with this fork to them.

**Source only.** This repository contains no game files, models, sounds or prebuilt APK. The only binary it includes is the open-source Khronos OpenXR loader. **You must legally own Half-Life** ([Steam](https://store.steampowered.com/app/70/HalfLife/)) and copy its `valve` folder to your headset, as described in the original README below.

## What this fork adds

**Teleport movement (the default)**
- Push the movement thumbstick forward to aim. A curved arc and a landing marker show where you'll land. Let go to teleport, and a short vibration confirms it.
- Pull the stick back to take one short step backwards. It won't put you into a wall or off a ledge.
- Walls, ceilings, slopes that are too steep and gaps you wouldn't fit through are rejected.
- While you ride a moving train or lift, you can only teleport to somewhere else on that same vehicle.
- Teleport is single-player only. Jump is off in teleport mode, except on ladders and in water.

**Train ride skip**
- On automatic train and tram rides, a "Hold X to skip the ride" prompt appears (A for left-handed control schemes). Hold the button for about half a second.
- The screen fades to black and the sound goes quiet while the game fast-forwards. Every trigger and level change still happens in order.
- Holding the button again, or taking damage, stops the skip. The prompt never appears on vehicles you drive yourself.

**Body and crouch**
- Always standing height: the in-game eye height stays at standing height whatever your real head height is.
- Crouch is press once to crouch and press again to stand, and it happens instantly with no slow slide.

**Comfort defaults and fixes**
- 45° snap turning, a 0.6 comfort vignette, recoil off and the FPS counter hidden.
- An existing `config.cfg` picks up these defaults once, on first launch. Anything you change after that is kept.
- New settings menu options: Teleport Movement, Show Teleport Marker, Train Ride Skip Prompt and Always Standing Height.
- Fixes for broken lines under menu text, overlapping video options and a repeated quit message.

### New cvars (set in `config.cfg`)

| Cvar | Default | Meaning |
| --- | --- | --- |
| `vr_movement_mode` | 1 | 1 teleport, 0 smooth thumbstick movement |
| `vr_teleport_button` | 0 | 0 thumbstick forward, 1 off-hand trigger, 2 off-hand grip |
| `vr_teleport_max_distance` | 500 | Maximum teleport distance (game units) |
| `vr_teleport_arc_strength` / `_gravity` / `_length` | 720 / 800 / 1200 | Shape of the aiming arc |
| `vr_teleport_step_distance` | 32 | Length of the step backwards |
| `vr_teleport_cooldown` | 0.25 | Seconds between teleports |
| `vr_teleport_marker` | 1 | Show the landing marker |
| `vr_teleport_jump` | 0 | Allow jumping in teleport mode |
| `vr_train_skip` | 1 | Show the train ride skip prompt |
| `vr_train_skip_speed` | 20 | How many times faster a skipped ride runs (2–50) |
| `vr_force_standing` | 1 | Always standing height (also turns off real-world crouch detection) |
| `vr_crouch_toggle` | 1 | Crouch button toggles |
| `vr_crouch_blink` | 0 | Blink the view instead of an instant cut when crouching |

### Things to know
- The app ID is `com.visculture.lambda1vr.teleportcomfort`, so it installs alongside the official Lambda1VR. Both apps use the same `/sdcard/xash` folder, so they share saves and `config.cfg`.
- The loading-screen controls guide is an image that isn't included here, so it shows the original Lambda1VR controls. The controls above are correct.

## Building this fork

The original "Building" section below is out of date. Instead you need:

- Java 17, the Android SDK, and **NDK 25.1.8937393**. Set `ANDROID_HOME` to your SDK folder (the `local.properties` from upstream points at a Windows path that Gradle ignores when it does not exist).
- Clone with submodules (this fork's four HLSDK repos carry the instant-crouch change):
  `git clone --recursive -b comfort-locomotion https://github.com/VisCulture/Lambda1VR.git`
- The clone path must not contain spaces (ndk-build fails on them).
- **OpenXR loader**: included. It is the unmodified Khronos OpenXR loader 1.0.34 (Apache-2.0). See `third_party/openxr_loader/` for its source, checksum and licenses.
- **Runtime assets** (not in the repo): the VR hand and weapon models, sounds and menu backgrounds come from the official Lambda1VR release APK. Run `scripts/fetch-official-assets.sh` to fetch them. The script downloads the v1.7.4 APK from [Team Beef's GitHub releases](https://github.com/Team-Beef-Studios/Lambda1VR/releases), checks its SHA-256 and copies its 194 extra asset files into `assets/`. It needs `curl` and `unzip`, and it never overwrites files that are already in the repo. These files belong to their authors (see https://www.lambda1vr.com/credits.html), and this fork does not redistribute them.
- Build: `cd Projects/Android && ./gradlew assembleRelease`. Without `-Pkey.store=...` and the related properties, the APK is signed with a debug key.

## Changes from upstream

All changes are on the `comfort-locomotion` branch. `master` tracks upstream. New files carry a GPLv3 header, and each modified file starts with a "Modified 2026-12 by VisCulture" note.

## License

Same as upstream. The engine and app code are under the **GNU GPL v3** (see `LICENSE`). The HLSDK submodules are under Valve's **Half-Life 1 SDK License**, which allows free, non-commercial use only. This fork is free and always will be.

Original Lambda1VR README follows.

---

![Lambda1VR Banner](https://www.lambda1vr.com/img/banner2.jpg)

# Lambda1VR

Lambda1VR is a port / mod of the Xash3D-FWGS Half-Life Engine for the Oculus Quest adding 6DoF weapon support and OpenGLES2.0 rendering.

```
Xash3D is a game engine, aimed to provide compatibility with Half-Life Engine, 
as well as to give game developers well known workflow and extend it.
Read more about Xash3D on ModDB: https://www.moddb.com/engines/xash3d-engine
```

### SideQuest
The easiest way to install this on your Quest is using SideQuest, a PC desktop app designed to simplify sideloading apps and games ( even beat saber songs on quest ) on Standalone Android Headsets like Oculus Quest and Oculus Go. It supports drag and drop for installing APK files!

Download the latest version of SideQuest here:
https://github.com/the-expanse/SideQuest/releases

Once you have installed Lambda1VR you will need to copy the game assets from a legally owned half-life install. Details below.


## IMPORTANT NOTE

This is solely an engine port/mod, no game assets are included whatsoever. YOU *MUST* LEGALLY OWN HALF-LIFE IF YOU WISH TO PLAY IT IN VR USING LAMBDA1VR.

The original half-life can be purchased on Steam:  https://store.steampowered.com/app/70/HalfLife/

*PLEASE NOTE:* Half-life: Source is *not* compatible.


## Copying the Full Game files to your Oculus Quest

Before attempting to start Lambda1VR you need to do the following:

- Install and start the application once until it shows the menu screen. At this point exit and you will find that a "xash" folder has been created on your headset. 
- Locate the install of half-life on your PC, if installed from Steam then it will be somewhere like C:/Program Files (x86)/Steam/steamApps/common/HalfLife/
- Copy the content of the "valve" folder to the newly created "xash/valve" folder on the Quest (This will take a long time)
- (optional) Copy the contents of the valve_hd folder into the valve folder now on your Quest (this gives you some nicer models). If you are a Mac user please read this post, otherwise you will get a crash: https://www.reddit.com/r/Lambda1VR/comments/cls57m/mac_running_halflife_with_hd_assets_on_quest/


## Save Games File

Save game files are stored on the internal memory of your quest in the xash/valve folder. This means that if you uninstall/reinstall Lambda1VR all the saves are retained. If you change headset just make sure you copy {quest}/xash/valve/save to the new Quest.
Any update will not affect any of your save game files.


## Controls

Before you ask... YES!, the crowbar has to be swung in real life to smash stuff! (except in multi-player, you still have to press the trigger I'm afraid).


### Left-handed people

Add the following cvar to your config.cfg file:  vr_control_scheme "10"

If left handed players wish to mirror the weapons to avoid seeing the gaps in some of the weapon models then set the following cvar in config.cfg:  vr_mirror_weapons "1"


### Button / Controller Mappings (Primary configuration)

#### "BackPack"

You can get quick access to the crowbar by reaching behind (so the controller is obscured) and then holding down the grip trigger, this will then auto-switch to the crowbar whilst the grip trigger remains held down. As soon as you release the grip you will switch back to the weapon you had selected previously. This is an excellent way to quickly smash boxes/vents etc without the hassle of cycling through the weapon selector for the crowbar.

#### Mappings

This is the primary/default button mapping, an alternative configuration that might suit smooth turn locomotion players will be coming soon..

|Dominant Hand Controller||
| --- | --- |
|Orientation/Position|Weapon Orientation/Position|
|Trigger|Fire Primary / Secondary|
|Grip (Hold)|Enable secondary fire|
|Grip (Quick Click)|Reload|
|Click Thumbstick|Use (action)|
|Thumbstick Left/Right|Turn|
|Thumbstick Up/Down|Select Weapon (Fire to accept new weapon)|
|A / X (depending on dominant hand controller)|Crouch*|
|B / Y (depending on dominant hand controller)|Jump|

\* If you physically crouch in real life, then when the proper duck mechanic is triggered in-game you will see a HUD indicator in the top-right of the view

|Off-hand Controller||
| --- | --- |
|Thumbstick|Move/Strafe|
|Menu Button|Menu|
|X / A (depending on off-hand controller)|Flashlight on/off|
|Y / B (depending on off-hand controller)|Toggle screen mode for cut-scenes (Show multi-player score table in multi-player games)|
|Orientation/Position|Flashlight Orientation/Position|
|Trigger|Hold down to run)|
|Grip (hold)|Weapon Stabilise (hold to remain active)*|
|Click Thumbstick|Enable/Disable Laser Aim|

\* Weapon stabilisation has a deadzone when the two controllers are less than 15cm from each other to prevent screwing up two-handed aiming with the Glock etc

## Command Line Parameters

It is possible to supply command line parameter to the xash engine (and the Lambda1VR wrapper) using the commandline.txt file. The following command line parameters are supported by Lambda1VR (for a list of command line params supported by the Xash3D engine please see the Xash3D documentation):

for example you might use:

```
xash3d -log --supersampling 1.5 --msaa 2
```

Which will set super sampling to 1.5 and msaa to 2.

|Parameter|Values|Desription|
| --- | --- | --- |
|supersampling|0.1 upwards (default: 1.25)|Sets the super (or under) sampling value|
|msaa|1, 2, 4 (default: 4)|Sets the MSAA anti-aliasing value|
|cpu|1-4 (default: 2)|Sets the CPU scaler|
|gpu|1-4 (default: 3)|Sets the GPU scaler|


## Things to note / FAQs

* Your screen name (for multi-player) can be set in the config.cfg file
* FPS counter can be enabled in the Video Options menu
* Weapon recoil is disabled by default.. if you want a more authentic experience it can be enabled with the cvar: vr_weapon_recoil 1
* If the player height is messed up. Try reseting the view by holding the home button for 2 seconds. After that go into the main menu and back into the game.
* After changing files in xash/vale folder, often the device needs to be restarted for the game to use the changed files.


## Known Issues

* Application crashes when you complete the Hazard Course
* No way to enter text
* Positional tracking doesn't really work on multi-player servers (unless you run your own server and set the following cvar:  sv_accelerate 10000), it sort of works if you hold down the "run" trigger, but it isn't very good
* Lambda1VR will crash if you haven't copied the half-life game assets to the right location, no warning, just crash
* Complaint when you exit that the app did not shutdown properly (or crashed or something).. since you are quitting this wasn't considered serious enough to hold up the release, but will be fixed in a future update
* The edges of some textures are still corrupting when the flashlight shines on them

## Future To-Dos

* Text entry / Virtual Keyboard - Frustratingly the Quest virtual keyboard isn't available through the native SDK :(


## Building

You need the following:

* Android Developer Studio
* Android SDK API level 24
* Latest Android Native Development Kit
* Oculus Mobile SDK 1.24.0
* The Lambda1VR folder should be below VrSamples in the extracted SDK
* Create a local.properties file in the root of the extracted Oculus Mobile SDK that contains the ndk.dir and sdk.dir properties for where your SDK/NDK are located (see Gradle documentation regarding this)
* To build debug you will need a _android.debug.keystore_ file placed in the following folder:
_oculus_sdk_dir_/VrSamples/Lambda1VR/Projects/Android

Alternatively you can use the docker image created by BrainSlugs83 which can be found here: https://github.com/BrainSlugs83/DockerOvrSdk


## Credits

I would like to thank the following teams and individual for making this possible:

* Baggyg - My long-time VR friend whose roles in this have been varied and all helpful, also the creator of excellent websites/artwork/assets for this mod and more recently becoming something of a MilkShape guru
* The Xash3D team / Uncle Mike
* GLE4ES without which this wouldn't have worked at all: https://github.com/ptitSeb/gl4es
* Max Vollmer for their 2017 Half-Life VR mod, of which I used and modified the 6DoF weapons code for this mod, the original code for which can be seen here: https://github.com/maxvollmer/Half-Life-VR
* The SideQuest team - For making it easy for people to install this
* https://github.com/formicsapien for the weapon models that were used in the first couple of releases
* Please go to https://www.lambda1vr.com/credits.html for a full list of credits for weapon models used in the current version


## Notice of Non-Affiliation and Disclaimers

Lambda1VR is not affiliated, associated, authorized, endorsed by, or in any way officially connected with Valve Corporation, or any of its subsidiaries or its affiliates.
Lambda1VR is an unofficial port of the Xash3D-FWGS engine, which was originally written by Uncle Mike as a fully compatible open-source GoldSrc engine alternative, more details on that extraordinary project can be found here: https://www.moddb.com/engines/xash3d-engine
However this port (Lambda1VR) is not affiliated, associated, authorized, endorsed by, or in any way officially connected with the Xash3D team.
This port was developed using the now deprecated Xash3D port found here: https://github.com/FWGS/xash3d


## Licensing

Lambda1VR is covered by the GPL 3.0 license which is inherited from the Xash3D-FWGS project.
The HLSDK sub-repository and associated works (which include the original 6DoF weapons code by Max Vollmer) are in a separate repository wholly covered with the Valve Corporation Half Life 1 SDK LICENSE (https://github.com/DrBeef/hlsdk-xash3d).
