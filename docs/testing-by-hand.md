# Testing by hand

The checklist for a 1.0 release of the native port. 1.0 means every item below confirmed by hand, no known bug open,
and the Steam Deck verified on real hardware ([porting.md](porting.md), "Decisions"). It covers only what CI cannot
test: CI builds every package, runs the attract mode for 60 seconds and two scripted replays from the unpacked
package with software OpenGL and keyboard input, and compares frames, timing and sound ([porting.md](porting.md),
"Platforms", "Replay check"). Real hardware, gamepads, rumble, GPUs, monitors and the rest of the game are left to a
person.

Test the packages of the release candidate: the `build.yml` artifacts of the main commit to be tagged (or the draft
release made from them), never a local build. Note the commit from the first line of `sb64.log` (`sb64: built from
commit <sha>`) once per platform, so each tick belongs to one build. Tick an item only when what you saw is what
"correct" says; anything else is a bug.

## Reporting

Every failure goes to the project's issue tracker with the **Bug report** form
(<https://github.com/CalenCyr/superbowling64-decomp/issues/new/choose>): the release version, platform and OS, GPU,
controller, steps, expected and actual, and `sb64.log` from that run attached. The log is written anew at each start,
so copy it before starting the game again. It lives in the data folder: the folder holding `sb64.exe`, the AppImage
or `SB64.app` when the game can write there, otherwise `%APPDATA%\sb64\` (Windows), `~/.local/share/sb64/` (Linux,
Steam Deck) or `~/Library/Application Support/sb64/` (macOS). Never attach ROM files, saves (`saves/`) or other game
data. A one-off issue with what you saw is better than none; "Report" under each section says what to add.

Where an item says "the log", it means `sb64.log`. The HAL's detailed messages (gamepads found, paks, pauses) are
only written with `SB64_TRACE=1` set in the environment; the checks below say when they need it.

## Steam Deck (real hardware)

Follow the Steam Deck steps of the release notes (`port/package/release-notes.md`) or the AppImage's `README.txt`.

- [ ] **Desktop Mode, first run.** Put `sb64-linux-x86_64.AppImage` and `rom.z64` in one folder (for example
  `/home/deck/Games/SuperBowling64/`), make the AppImage executable in Dolphin (Properties > Permissions > "Is
  executable"), double-click it. Correct: the game starts with the logos and the title; `settings.cfg`, `input.cfg`
  and `sb64.log` appear beside the AppImage, and the log names that folder (`sb64: data folder <path> (portable)`).
- [ ] **Desktop Mode, fullscreen.** Alt+Return switches between the window and fullscreen; the picture keeps its 4:3
  shape with black bars, never stretched.
- [ ] **Gaming Mode via Add a Non-Steam Game.** In Desktop Mode, Steam > Games > Add a Non-Steam Game to My Library >
  Browse > the AppImage > Add Selected Programs; return to Gaming Mode and start it from the library. Correct: it
  starts and fills the screen, sound plays, and the data folder is still the AppImage's (the same `saves/` as in
  Desktop Mode).
- [ ] **Deck controls.** With Steam Input's default "Gamepad" layout, the defaults of `input.cfg` hold: A is the N64
  A (`south`), X is B (`west`), L2 is Z (`lefttrigger`), L1 is L, R1 and R2 are R, the menu button is Start, the
  D-pad is the D-pad, the left stick is the N64 stick, and the right stick, B and Y are the C buttons (`east` C-down,
  `north` C-left). Correct: every menu and a whole game can be played with the Deck alone.
- [ ] **L3+R3 quits.** Clicking both sticks together quits at once to Steam (status 0). Correct: no crash dialog; the
  log ends with `sb64: quit (leftstick+rightstick) at retrace N`. Clicking one stick alone does nothing.
- [ ] **Exit Game from Steam's menu** quits the same way (the log names `quit event` or `window closed`).
- [ ] **Suspend and resume** (the power button) in the middle of a game. Correct: the game resumes where it was,
  with sound; note what it does if it does not.
- [ ] **Rumble** on the Deck (see "Gamepads and rumble"), with the game's rumble option on.

Report: the SteamOS version (Settings > System), Desktop or Gaming Mode, and the Steam Input layout if it is not the
default.

## Gamepads and rumble

One check per kind of controller you have: an Xbox-style pad (XInput), a PlayStation pad (DualShock 4 or
DualSense), the Steam Deck's controls, and any other.

- [ ] **Each controller, wired and wireless,** plugged in before the game starts and while it runs (hotplug).
  Correct: it plays on the first free port (the keyboard shares port 1 with the first gamepad), with the default
  layout above; unplugging and plugging it back in mid-game keeps it working. With `SB64_TRACE=1` the log names it
  (`in_sdl: gamepad "<name>" on port N, rumble`).
- [ ] **Two controllers, two players.** The second gamepad plays port 2 in a two-player game. Correct: each player
  controls only their own turns.
- [ ] **The stick.** Full deflection reaches the game's full range and a released stick does not drift the aim.
  Correct: aiming and the throw feel as precise as the keyboard's arrow keys, or better.
- [ ] **Rumble.** With the game's own rumble option on (game select's options; it is saved with the game), play a
  game: the gamepad rumbles wherever the game drives its Rumble Pak. Correct: short pulses on the controller of the
  player concerned, which stop; nothing keeps rumbling after a turn, a pause or a quit. With `rumble = 0` in
  `input.cfg` nothing rumbles, and with `rumble_strength = 50` it is weaker.
- [ ] **A controller without rumble** (or `rumble = 0`): the game's Rumble Pak prompts do not hang.

Report: the controller's make and model, wired or wireless (Bluetooth, dongle), and on Linux whether Steam was
running (Steam Input changes what the game sees).

## Remapping (`input.cfg`)

Bindings live in `input.cfg` in the data folder, written with the defaults on the first run; `settings.cfg` holds
the display and other options, not the controls.

- [ ] **Keyboard rebinding.** Change `keyboard.a = X` to another key (an SDL key name, such as `Space`) and restart.
  Correct: the new key is A and X no longer is.
- [ ] **Gamepad rebinding.** Change `gamepad.a = south` to `east` and restart. Correct: the right face button is A.
- [ ] **`gamepad.stick = right`** makes the right stick the N64 stick.
- [ ] **The port's keys.** Rebind `keyboard.screenshot`, `keyboard.fast_forward`, `keyboard.fullscreen` and
  `keyboard.quit` (modifiers such as `Ctrl+` or `Alt+` allowed), and `gamepad.quit` (a chord such as
  `leftstick+rightstick`, or `none`). Correct: each works as bound; `none` disables it.
- [ ] **A bad line** (an unknown name or input). Correct: the game starts, the log names the line (`sb64:
  input.cfg: ...`), and every other binding still works.
- [ ] **A deleted `input.cfg`** is written again with the defaults (`sb64: wrote <path> with the defaults`).
- [ ] **`keyboard_port`, `deadzone`, `stick_range`, `controller_pak` and `pak_mode = swap`** (with the `pak_swap`
  input: P, or the gamepad's `back`) behave as their comments in `input.cfg` say.

Report: the `input.cfg` lines you changed.

## Real GPUs, monitors and display settings

One pass per GPU vendor you can reach (NVIDIA, AMD, Intel), on Windows and on Linux (Mesa, and NVIDIA's own driver).

- [ ] **First start, defaults.** Correct: a 640x480 window (`resolution = 2x`), the original 4:3 picture, the logos,
  the title and its demo game, music and sound; no black or garbled screens, missing textures or flicker.
- [ ] **A full game on that GPU** (any mode). Correct: lanes, pins, characters, fog and the HUD look as on an N64,
  the picture is smooth, and nothing flickers or tears.
- [ ] **Fullscreen.** Alt+Return (Alt+Enter on Windows) and `fullscreen = 1` give borderless fullscreen at the
  desktop's resolution, 4:3 with black bars. Correct: switching back and forth, and Alt+Tab out and back, leave
  the picture correct.
- [ ] **Resizing the window** to odd sizes: the picture keeps its shape in the largest rectangle that fits.
- [ ] **Vsync** (on by default in a window; `SB64_VSYNC=0` turns it off). Correct: no tearing with it on; the game's
  speed is the same with it off (the game runs at most 30 frames a second by its own timer, never by the display).
- [ ] **High-refresh monitors** (120, 144, 165 or 240 Hz). Correct: the game runs at the same speed as on a 60 Hz
  display (a game takes the same time, the music the same tempo).
- [ ] **`resolution`** at `1x`, `3x`, `4x` and `window`. Correct: sharper or blockier as set, never stretched; with
  `window` the picture follows each resize.
- [ ] **`msaa`** at `2`, `4` and `8`: smoother edges, nothing missing.
- [ ] **A laptop with two GPUs** (if available): the game starts on either.

Report: the GPU, driver version, monitor refresh rate and resolution, and the `settings.cfg` lines that differ
from the defaults. A screenshot (F12, in `screenshots/`) helps for a drawing bug.

## Every game mode, played to its end

Game select's first menu (`GS_ModeMenu`, `src/gscode/59490.c`) has five choices; the names below are the code's
working names, since the menu's labels are images. Play each with one player against the computer where it offers
that, and once with two players, to the screen it ends on.

- [ ] **Top left, first sub-mode: the team game.** The team-size menu that follows has three choices: left, one
  player a team; right, two a team; below, the pair game (`GA_PairGameLoop`). Play all three to ten frames.
  Correct: the results screen shows the score sheets; leaving it saves the records and returns to game select.
- [ ] **Top left, second sub-mode: the par game** (one or two players, each frame scored against its par). Correct:
  its par card during play, and its own results page.
- [ ] **Top left, third sub-mode** (fixed pin setups, `GA_ScoreSetupGame`). Correct: ten frames, then the results
  screen.
- [ ] **Top right: the duel** against a computer character (`GA_DuelLoop`), won once and lost once. Correct: the
  duel results (each game's score, games won, the winner, a win or a loss tune); a win unlocks the opponent's
  character. Its two-choice menu's right-hand choice opens the character menu (the eight characters' models and
  animations); check it too.
- [ ] **Bottom left: the pin editor** (one player; set the pins, then throw at them). Correct: the pins set are the
  ones thrown at and every throw ends the frame. The results overlay has no screen for this mode, so it is left
  from the pause menu, back to game select; note anything else that ends it.
- [ ] **Bottom right: the distance mode** (two players on two lanes, `GA_DistanceLoop`). Correct: strikes, runs and
  splits push the other lane's marker on, misses pull the player's own back, and the game ends on its results menu.
- [ ] **Centre: the options** (difficulty, music, music volume, rumble), the sound test, the records page and the
  credits. Correct: each opens and returns; the options are saved with the next save (leaving a results screen, or
  quitting from the pause menu) and survive a restart.
- [ ] **The pause menu** (Start during a game): resume, and quit back to game select (quitting saves first).
- [ ] **A perfect game (300)** or a first finished game, if you get one: its message is shown once.
- [ ] **The Controller Pak screen** (hold Start while the game starts): lists the game's note; deleting it works.

The motion editor (`CACODE  SYS`), the scene viewer (`PVCODE  SYS`) and the maze (`MGCODE  SYS`) are development
overlays that no retail path reaches ([architecture.md](architecture.md), "Overlays and scenes"); they are not part
of this checklist.

Report: the mode, the number of players and characters, and the frame where it went wrong.

## Saves

The Controller Pak note is `saves/NBWE-port1.bin` in the data folder (one file per port that holds a pak).

- [ ] **First run.** With no `saves/`, the game's boot check offers to create its note; accept. Correct:
  `saves/NBWE-port1.bin` appears (256 bytes).
- [ ] **Saves survive quit and restart.** Finish a game (the results save the records) and change an option, quit
  (Ctrl+Q, L3+R3 or closing the window), start again. Correct: no "damaged" prompt, the records page shows the
  game, and the options are as set.
- [ ] **Quitting during a save.** Quit (Ctrl+Q or L3+R3) at the moment the game saves: as the results screen is
  left, as the pause menu's quit saves, and as the note is created on a first run. Correct: the game may run on
  for a moment (the log says `sb64: quitting once the Controller Pak save is written`), then quits; the
  next start loads the save without a "damaged" prompt, and no `NBWE-port1.bin.tmp` is left in `saves/`.
- [ ] **Killing the game** (Task Manager, `kill -9`) during play, then starting again. Correct: the last save is
  intact.
- [ ] **A damaged save** (a copy of the note cut to a few bytes). Correct: the game offers its repair; the old file is
  moved aside as `NBWE-port1.bin.damaged`.
- [ ] **Unlocks** (a character won in a duel) survive a restart.

Report: whether the data folder was portable or per-user, and the log. Do not attach the save file.

## Opt-in settings (`settings.cfg`)

Each option is off or at the original's value by default ([porting.md](porting.md), "Settings"). Change one at a
time, restart, and check.

- [ ] **`aspect = 16:9`**, then `16:10`, `21:9` and `window`. Correct: 3D views widen to the screen's edges (the
  vertical view stays), the split screen stays split down the middle, fades cover the whole width, and 2D screens
  (title, menus, the results' picture) stay 4:3 with black bars. Nothing pops in or out at the new edges.
- [ ] **`hud_anchor = view`** with a wide `aspect` in a two-player split screen: each view's HUD moves with its view.
- [ ] **`frame_interpolation = 1`**: 60 frames a second in play; menus and 2D screens at 30. Correct: smooth motion
  of the ball, pins, characters and camera; no wobbling objects, no ghost frames at camera cuts, the HUD steady.
- [ ] **`frame_interpolation = display`** on a high-refresh monitor: one frame per refresh, the same smoothness, the
  game at its normal speed.
- [ ] **Interpolation and the lane preview** (game select, choosing a lane): with `frame_interpolation = 1` the
  preview grows smoothly, with no black edge around it during the growth.
- [ ] **Interpolation with the pause menu** (Start): pausing and resuming shows no jump or stray frame.
- [ ] **Interpolation with fast forward** (hold Tab): fast forward shows no in-between frames, the sound is muted
  while held and comes back in time when released.
- [ ] **Fast forward without interpolation**, and `fast_forward_speed` at `1` and `16`.
- [ ] **`resolution`, `window_size` and `msaa`** (see "Real GPUs").
- [ ] **`skip_intro = 1`**: the game starts at the title, without the two logos. Holding Start at start still opens
  the Controller Pak screen.
- [ ] **`pause_on_focus_loss = 1`**: clicking another window stops the game and its sound and the window title says
  "paused"; clicking back resumes from the same moment, sound in time.
- [ ] **`fullscreen = 1`** starts in fullscreen.
- [ ] **A bad value** (`aspect = 5:4`): the log names it and the game starts with the default.
- [ ] **F12** writes `screenshots/sb64-YYYYMMDD-HHMMSS-mmm.png` in the data folder.

Report: the whole `settings.cfg` (it holds no personal data) and the monitor's refresh rate.

## A one-hour session

- [ ] **Play for an hour** without quitting (a mix of modes, menus and the attract mode). Correct: the music and
  sound effects stay in time with the picture to the end (no drift, crackle or gaps), the game's speed does not
  change, and it does not crash or stall.
- [ ] **Memory.** Watch the game's memory in Task Manager (Windows) or `top`/System Monitor (Linux, the Deck's
  Desktop Mode) at the start and after the hour. Correct: about the same; it does not keep growing.

Report: the memory figures at the start and the end, and when the sound first drifted.

## The data folder and `sb64.log`

- [ ] **Portable.** Game and `rom.z64` in a writable folder: every file the game writes is there, and the log's
  second line is `sb64: data folder <that folder> (portable)`.
- [ ] **Per-user.** Game in a folder you can't write to (Windows: `C:\Program Files\...`; Linux: a folder after
  `chmod a-w`), `rom.z64` in the per-user folder. Correct: the log says `(per-user, game folder not writable)` and the
  files go to `%APPDATA%\sb64\` or `~/.local/share/sb64/`.
- [ ] **The log's first line** is `sb64: built from commit <sha>`, the release's commit.
- [ ] **No ROM, or a wrong one.** Correct: a message box says the ROM is missing or not the right one and names the
  log; the log says the same.
- [ ] **A ROM given on the command line** or in `SB64_ROM` is used.
- [ ] **Windows:** `sb64.exe` opens no console window; started from `cmd` or PowerShell it prints its messages there.
  SmartScreen's first-run warning ("More info" > "Run anyway") is the only warning.
- [ ] **Linux:** the AppImage runs by double-click on a desktop (GNOME, KDE) and from a terminal; without FUSE,
  `--appimage-extract-and-run` still finds `rom.z64` beside the AppImage.

Report: the folder, whether it was writable, and the log.

## macOS (untested on real hardware)

Releases carry the universal package, `sb64-macos-universal.zip` (Apple Silicon and Intel), marked untested on real
Mac hardware: CI builds and tests it only with Apple's software renderer. Test that zip from the draft release (or the
CI artifact `sb64-macos-universal` of the same commit).

- [ ] **First launch with Gatekeeper.** Unzip, move `SB64.app` to a folder of its own with `rom.z64` beside it, and
  open it. On macOS 15 and later: try to open it once, then System Settings > Privacy & Security > "Open Anyway".
  Correct: after that one approval it opens with a double-click, and the ROM beside it is found (App Translocation is
  over).
- [ ] **In `/Applications`:** with `SB64.app` in `/Applications` and `rom.z64` in
  `~/Library/Application Support/sb64/`, the game starts, and the log there (`sb64.log`) says
  `data folder ~/Library/Application Support/sb64/ (per-user, game folder is an Applications folder)` (the full path).
  Correct: nothing is written to `/Applications` besides `SB64.app`, even with an administrator account.
- [ ] **A game, a gamepad, fullscreen and Retina** (a sharp picture on a high-DPI display), as in the sections above.
- [ ] **Apple Silicon and Intel**, if both are available.

Report: the macOS version, the Mac model (Apple Silicon or Intel) and which zip.
