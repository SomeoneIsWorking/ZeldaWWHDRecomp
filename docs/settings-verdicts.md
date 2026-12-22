# Settings: what stays in the player's menu

Every setting a player can reach in v0.6.2, in the Settings window, the pause-menu page and the window's own
buttons, with a verdict (plan [0002](plans/0002-options-in-the-games-own-menus.md)). Proposed on 2026-12-22, not
decided yet.

- **Keep**: a plain choice in the new menu.
- **Auto**: the game decides for the device. A value already in settings.ini or controls.json still wins.
- **Out**: only in settings.ini or developer mode. A saved value still works.

## Graphics

| Setting | Verdict | Becomes |
|---|---|---|
| Internal resolution | Keep | Picture quality: Automatic, Sharper, Longer battery |
| Frame rate | Keep | Movement: Smooth, Original (30 a second) |
| Aspect ratio | Keep | Picture shape: Fill the screen, Original 16:9 |
| Dynamic resolution | Auto | part of Picture quality |
| Grass draw distance | Auto | part of Picture quality |
| Anisotropic filtering | Auto | part of Picture quality |
| Edge smoothing (FXAA) | Auto | part of Picture quality |
| Sharper text | Auto | on |
| Ambient occlusion | Auto | part of Picture quality |
| Full-size occlusion depth | Auto | part of Picture quality |
| Full-size torchlight | Auto | part of Picture quality |
| Constrain HUD to aspect ratio | Auto | follows the picture shape |
| Variable refresh display | Auto | read from the display |
| Keep game speed | Auto | on |
| HDR output | Auto | on when the display has it on |
| SDR curve in HDR | Auto | |
| HDR format | Auto | |
| Paper white | Auto | read from the display |
| Automatic peak brightness | Auto | on |
| Peak brightness | Auto | read from the display |
| Presentation mode (Vulkan) | Auto | |
| GPU choice | Auto | the fastest one |
| Renderer | Auto | |
| GPU driver (Android) | Auto | |
| Faster rendering (replayed draws) | Auto | |
| Heat protection (Android) | Auto | |
| Keep off the fastest cores (Android) | Auto | |
| Record graphics on a second thread | Auto | |
| Smooth frame pacing | Auto | |
| Gameplay field of view | Out | |
| Bloom strength | Out | |
| Horizon haze | Out | |
| Clouds | Out | the original ones |
| Cloud shadows | Out | |
| Sharpening (CAS) | Out | |
| Colour saturation | Out | |
| Exposure | Out | |
| Highlight expansion | Out | |
| Settings menu brightness | Out | |
| Stereoscopic 3D: output, depth, convergence, swap eyes | Out | |
| Uncapped | Out | |
| Performance overlay | Out | |
| Detailed performance profiling | Out | |
| Force RGB vertex fallback | Out | |
| Convert vertices on the CPU, conversion class | Out | |
| Vertex conversion diagnostics | Out | |
| Shader cache: rebuild, export template | Out | |
| Write a log file | Out | |
| Share log, include save files | Out | |

## Display

| Setting | Verdict | Becomes |
|---|---|---|
| Full screen | Keep | desktop windows only; a handheld is always full screen |
| Hearts, rupees, magic and buttons fade (Minimal HUD) | Keep | Hearts and buttons: Always shown, Only when needed |
| GamePad screen (view) | Auto | one screen on a handheld or TV |
| One screen (handheld) | Auto | on |
| Fill GamePad bars with background | Auto | on |
| Picture scaling | Auto | |
| Large Picto Box view | Auto | on with one screen |
| Song list while conducting | Auto | shown |
| UI size | Auto | |
| Touch buttons | Auto | hidden while a controller is connected |
| On-screen controls | Auto | |
| Each HUD fade by itself | Out | |
| Picture-in-picture: position, size, opacity | Out | |
| Swap TV and GamePad displays | Out | |
| Touch style, right half, show sticks, thumb follow | Out | the Flexible style |
| Swipe speed, swipe speed on the boat | Out | follows Camera speed |
| Context buttons and their four options | Out | |
| ZL tapped, items by tap, put away the sword | Out | |

## Audio

| Setting | Verdict | Becomes |
|---|---|---|
| Master volume, mute | Keep | Sound volume, on the first page |
| Speakers (stereo, surround) | Auto | read from the device |
| GamePad sounds through main speakers | Auto | on with one screen |
| GamePad sounds volume | Out | |
| Menu sounds | Out | on, as in the game |
| Speaker test | Out | |

## Controls

| Setting | Verdict | Becomes |
|---|---|---|
| Button prompts | Keep | Button pictures: Automatic, Xbox, PlayStation, Nintendo |
| Face-button layout | Keep | A and B: As printed, Swapped |
| Bindings | Keep | Change buttons |
| Invert camera up/down | Keep | Camera up and down: Normal, Reversed |
| Invert camera left/right | Keep | Camera left and right: Normal, Reversed |
| Camera speed | Keep | Camera speed: Slow, Normal, Fast |
| Rumble | Keep | Vibration |
| Gyro aiming | Keep | Aim by tilting; only with a controller that can |
| Mouse sensitivity | Keep | Mouse speed; only once a mouse is used |
| Shoulder names | Auto | follows Button pictures |
| Face button colours, coloured button text | Auto | follows Button pictures |
| GameCube layout | Auto | with a GameCube controller |
| Wii U GamePad or Pro Controller | Auto | |
| Skip controller selection | Auto | on |
| Rumble on (device) | Auto | |
| Controller input in the background | Auto | off |
| Direct camera | Auto | on |
| Mouse camera, mouse wheel | Auto | on once a mouse is used |
| Talks and shops by touch or mouse | Auto | on |
| Hold A to go on in talks | Auto | on |
| Fast forward while a talk is held | Out | replaced by skipping |
| Right stick up/down, zoom while holding | Out | |
| First-person aiming stick | Out | |
| Wheel zoom, wheel smoothing | Out | |
| First-person sensitivity | Out | |
| Walking direction | Out | |
| Camera swings behind Link | Out | |
| Direct camera as fast on the boat | Out | |
| Pinch changes the field of view | Out | |
| Stick dead zone | Out | |
| Slow walk speed | Out | |
| Gyro tuning | Out | |
| L turns the GamePad page | Out | |
| Home / Guide button | Out | |
| File select Quit button, Settings page in the pause menu | Out | always there |
| iPhone as the GamePad, paired phones | Out | |
| Restore earlier bindings, controller details | Out | Change buttons has one Reset |
| Shortcuts tab (every shortcut) | Out | |

## Gameplay

| Setting | Verdict | Becomes |
|---|---|---|
| Skip cutscenes (plan 0001) | Keep | Skip cutscenes |
| Instant text, no pauses in texts | Keep | Text: At once, Original |
| Quick doors, fast scene changes | Keep | Doors and loading: Quick, Original |
| Automatic wind | Keep | Sailing wind: Follows the boat, Original |
| Fix original game bugs | Auto | on |
| Fast forward: on, speed, button, mute | Out | replaced by skipping |
| Walk-through doors open with A | Out | |
| Letterbox while targeting | Out | |
| First-person shortcut | Out | |
| Enemy lock-on: on, range, cycling | Out | |
| Quick-use locked items | Keep | Use items while locked on |
| Run and swim speed | Keep | Running and swimming: Fast, Original |
| Run boost time, cooldown, bar | Out | |
| Ladder, sidle, ivy, ledge and climbing speed | Keep | Climbing: Fast, Original |
| Sailing speed, Swift Sail speed | Keep | Sailing: Fast, Original |
| Pushing and pulling speed (does not exist yet) | Keep | Pushing: Fast, Original |
| Jump anywhere, double jump, no automatic jumps | Out | |
| Deku Leaf: wave to rise, height | Out | |
| Item ring | Out | |
| Classic Wind Waker (speedrun) | Out | |
| Cheats | Out | |
| Story items | Out | |

## Saves, mods and the rest

| Setting | Verdict | Becomes |
|---|---|---|
| Language | Keep | Language |
| Quit | Keep | Quit the game |
| Game progress, percent on screen | Keep | Progress |
| Achievements | Keep | inside Progress |
| Mods: on or off | Keep | Mods; only shown once a mod is installed |
| Crash recovery | Auto | on |
| Check for new mods | Auto | off until a mod is installed |
| Achievement pop-up, jingle, earn with cheats, reset | Out | |
| Change Link's name | Out | |
| Link's look and colours | Out | |
| Save states: slots, full states, save path | Out | |
| Save folder, open folders, bug-report copy | Out | |
| Mod profiles, list source, code mods, GameCube source | Out | |
| Story system | Out | |
| Randomizer | Out | |
| World editor | Out | |
| About, credits and licences | Out | a page of its own from the title screen |

## The menu

- **Options**: Picture, Controls, Gameplay, Sound volume, Language, Progress, Mods (if any), Quit the game.
- **Picture**: Picture quality, Movement, Picture shape, Hearts and buttons, Full screen (desktop).
- **Controls**: Button pictures, A and B, Change buttons, Camera up and down, Camera left and right, Camera speed,
  Vibration, Aim by tilting and Mouse speed (only with that hardware).
- **Gameplay**: Skip cutscenes, Text, Doors and loading, Faster actions, Sailing wind, Use items while locked on.
- **Faster actions**: Climbing, Pushing, Sailing, Running and swimming.
