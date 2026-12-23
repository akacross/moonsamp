# Changelog

## Unreleased

**Fixed**

- A crash at `moonsamp.asi+0x148CC` when the mouse moved after a Direct3D
  reset had failed: DXVK then reports success but gives no back buffer.

## 0.13.0

**Added**

- CLEO+'s script events for MoonLoader scripts, as callbacks in
  cleoplus.lua: chars, cars and objects created and deleted, the pause menu
  opening, char damage, car weapon damage and bullet impacts
  (`cp.setScriptEventCharCreate(true, function(char, model) ... end)` and
  the rest). They run from the script's own thread on its next frame.
- CLEO+'s drawing opcodes, for CLEO scripts and in cleoplus.lua:
  `drawTexturePlus`, `drawString` and `drawStringExt` draw a sprite or text
  once at one of CLEO+'s eleven draw events (before or after the HUD, the
  radar, the blips and the rest).
- CLEO+'s CLEO blips: `addCleoBlip` and `removeCleoBlip` put a blip with
  any texture and alpha on the radar and map, outside the game's blip list.
- CLEO+'s render objects: `createRenderObjectToCharBone` and
  `createRenderObjectToObject` draw a model on a char's bone or on an
  object, with its offset, rotation, scale and auto-hide set by the
  `setRenderObject*` functions. One goes when its owner does.
- CLEO+'s special models and characters: `loadSpecialModel` reads a DFF
  and TXD from the game folder for `createRenderObjectToCharBoneFromSpecial`
  and `createRenderObjectToObjectFromSpecial`; `loadSpecialCharacterForId`
  loads a special ped model into a model id.
- CLEO+'s last opcodes: `getTextureFromSprite` (the texture of a sprite
  from MoonLoader 026.5's `loadSprite`), the FX ones (`getFxSystemPointer`,
  `addFxSystemParticle`, `isFxSystemAvailableWithName`) and the second
  player (`setCharSecondPlayer`, `disableSecondPlayer`,
  `fixTwoPlayersSeparatedCars`).
- With SAMPFUNCS installed, moonsamp stays off. newopcodes.lua, cleo5.lua
  and cleoplus.lua now run their opcodes through CLEO's handlers then
  (NewOpcodes.cleo, CLEO 5, CLEO+.cleo), and a lib whose plugin is
  missing errors. Before, every call returned nothing. moonsamp.asi exports
  `moonsamp_active` to say which runs them. The audio stream functions and
  the script events still need moonsamp.

**Fixed**

- A string passed as a char * (MoonLoader passes strings over 255 bytes
  that way) reached about 30 opcodes as an empty string: they read only the
  copy, which was left empty. Among them NewOpcodes' bone and car component
  names, texture paths and texts.
- NewOpcodes' 0D77 (`hideObjectAtomic`) cleared all of an atomic's flags
  instead of just its render flag. 0D7C (`loadTextureDdsFromFile`) cut the
  last four characters off a path with no `.dds`.

- `requestPriorityModel` from Lua put a stack address in the game's
  script resource list, where it stayed.
- Pressing Alt+Enter twice under DXVK crashed the game with a stack
  overflow, as did switching a launcher's display between borderless and
  fullscreen. DXVK hooks the game window's procedure in fullscreen and can't
  take its hook out from under the procedures added after it, so back in
  fullscreen its old hook sends every message round the chain again.
  moonsamp's procedure now sees a message come back and passes it on to the
  game's own procedure, once.
- Windowed after Alt+Enter under DXVK, the game got no window messages:
  DXVK's old hook ends each one in DefWindowProc once DXVK has let go of
  the window. moonsamp points DXVK's two DefWindowProc imports, which
  nothing else in its d3d9.dll uses, at the game window's own procedure.

## 0.12.0

**Added**

- Every SAMPFUNCS opcode for CLEO scripts. The ones that were stubs now work
  as SAMPFUNCS 5.7.1 does them: drawing (lines, boxes, polygons, fonts and
  text, textures, raw primitives, render states), timers, global functions,
  downloads, emulated key presses, window/game screen conversion, screen to
  world, and threads at a label.

## 0.11.8

**Fixed**

- A script could not register a command SA-MP has itself (`/dl`, for one):
  moonsamp refused the name, and `sampIsChatCommandDefined` said it was
  taken. As with SAMPFUNCS, a script now takes over SA-MP's own command in
  its slot and SA-MP gets it back when the script unregisters it or ends.
  A command another module added is still refused.

## 0.11.7

**Fixed**

- With Open Limit Adjuster 2.0+, which moves the script space off 0xA49960,
  MoonLoader's `PLAYER_PED` stayed 0 and every call on it faulted (reads at
  0x46C and 0x718). MoonLoader reads `$PLAYER_ACTOR` through the address it
  saw at load; moonsamp now points MoonLoader 026.5's and 027's read and stored
  base at the moved space.
- SAMPFUNCS, CLEO+ and global-variable opcodes read and wrote the old script
  space under that limit adjuster; they follow the moved one.

## 0.11.6

**Fixed**

- MoonLoader v.027.0-preview3: every audio stream function did nothing, because
  027's AudioStream userdata reaches its object another way and the BASS
  channel came out 0. The channel is now found by trying each layout and
  asking BASS which handle is real.
- With CLEO 4, text labels and FXT files (`addTextLabelFormatted`, `loadFxt`)
  read back empty on 0.3.DL: another hook sits over CLEO 4's, so CLEO's labels
  never reached CText::Get. moonsamp keeps them itself unless CLEO is 5.
- CLEO+ `isCharReallyInAir` said a ped in a car was in the air: a riding ped
  has no physics of its own. Its vehicle answers now (CLEO+ gets it wrong too).
- CLEO+ `getModelType` returned a large number: the game's answer is a byte
  in al, and the rest of eax was read too.

## 0.11.5

**Added**

- CLEO+ for MoonLoader scripts, with or without CLEO: 139 of its opcodes in
  `moonloader/lib/cleoplus.lua` (cars, chars, objects, weather, pickups,
  input, weapon infos, models, the camera, AI flags, pad and camera locks,
  last-frame damage, save slot, model names), plus its easing and noise in
  Lua. What MoonLoader, Lua, newopcodes.lua or cleo5.lua already do is left
  out, each with what to use instead, in docs/cleoplus.md; events, drawing,
  blips, render objects and the rest come later.
- docs/moonloader027.md: MoonLoader v.027's pickup functions and
  `isCursorActive`.
- SAMPFUNCS opcodes for CLEO scripts: memory, arrays, strings, math,
  quaternions, line of sight, keys, modules and the clipboard (README,
  "SAMPFUNCS opcodes for CLEO scripts"). The rest of SAMPFUNCS' opcodes are
  stubs that step over their parameters: with CLEO 4, PointOverAlert.cs's
  0C29 jumped to address 0 every frame and froze the game.
- 0B2D / 0B2E (SA-MP memory by offset) take SAMPFUNCS' R1 offsets on every
  build: known ones (the nametag drawer, as samp++.cs patches it) move to the
  running build's; any other is not written outside R1, where it would land
  in other code.

**Fixed**

- CLEO scripts that end an opcode's arguments early, like 0AF8 with no color
  (PointOverAlert.cs): the missing argument read the end marker, the script
  ran on from mid-opcode and the game crashed writing to address 0. A
  missing int, float or string is now 0 or empty, and 0AF8's color white.

## 0.11.4

**Fixed**

- MoonLoader v.027.0-preview3: the script finaliser hook from 0.11.3 was
  only found on v.026.5-beta, so on 027 a reloaded script kept its old chat
  commands (the new script was refused the name, and typing the command
  could crash). The hook now knows both builds; moonsamp.log names the one
  it found.
- MoonLoader v.027.0-preview3: the console showed nothing from
  moonloader.log, because 027 writes it with the C runtime's `fwrite`, not
  `WriteFile`. Both are followed now.

## 0.11.3

**Fixed**

- A reloaded MoonLoader script crashed the game when its chat command was
  typed. MoonLoader never unregisters a script's commands when it ends, so
  the old registration stayed, the new script was refused the name, and the
  command ran the dead script's callback. moonsamp now hooks MoonLoader's
  script finaliser (v.026.5-beta) and unregisters an ending script's
  commands; a MoonLoader build where it isn't found is logged, and commands
  then behave as before.

## 0.11.2

**Fixed**

- Without CLEO, text labels and FXT files (`addTextLabelFormatted`,
  `loadFxt`, `unloadFxt`) did nothing when another mod had hooked
  CText::Get with a `jmp [address]` (seen on 0.3.DL through the URP
  launcher): moonsamp only went over SA-MP's plain jmp. It now goes over a
  `jmp [address]` or a push / ret too, and the other hook still answers
  every other text. A start it cannot go over is logged once, not on each
  label.

## 0.11.1

**Fixed**

- A texture freed with `cleanLoadedTexture` (0D7D) while a shape or sprite
  using it was still queued was drawn after it was freed, corrupting memory
  (a DXVK crash at d3d9.dll+0x13C1F2). The game skips its 2D pass while
  the menu is up or the screen fades in, so a queue could outlive its
  frame. 0D7D now drops queued shapes and sprites with that texture, and
  what was queued for a frame that drew nothing is cleared.

## 0.11.0

The rest of NewOpcodes: drawing and audio streams, so all 126 of its
opcodes run. The in-game check passes 9 of 9 beside CLEO 5, and everything
it draws shows.

**Added**

- NewOpcodes drawing: 2D shapes and their vertices, sprites (plain,
  gradient, turned), texts in the game's fonts, temporary coronas, lights,
  temporary and permanent shadows, spotlights, and textures from TXD, PNG,
  BMP or DDS files. Shapes, sprites and texts are drawn once a frame under
  the HUD; nothing is hooked until a script draws.
- NewOpcodes audio streams (0D67-0D71) on BASS: position in seconds,
  effects and their parameters, attributes and 3D attributes. NewOpcodes
  itself has them as empty stubs.
- `newopcodes.lua` has a function for each; its audio ones take
  MoonLoader's AudioStream handles, as `cleo5.lua`'s do.

**Fixed (against NewOpcodes)**

- Spotlights draw: NewOpcodes never installs its spotlight hook.
- Permanent shadows last their time, not 1 ms, and a turned shadow keeps
  its shape.
- Shape vertices go to the pointer a script gives.

## 0.10.0

CLEO 5's own opcodes for MoonLoader scripts, with or without CLEO. The
in-game check passes 28 of 28 with no CLEO and beside CLEO 5.5.0.

**Added**

- 66 of CLEO 5's opcodes (0DD5, 2000-2801): input (keys just pressed, keys
  in a range, key emulation, controller keys, key names), debug output
  (trace, breakpoint, log to file), files (0A9A-0A9C, positions, blocks,
  CLEO's virtual paths, write times), memory (copy, offset reads and
  writes, compare, the game's script list), audio streams, text (tests,
  FXT files, formatted labels, text on screen), math (bits, random picks)
  and INI deletes.
- `moonloader/lib/cleo5.lua`, in the zip: a function per opcode, named
  after it (`isKeyJustPressed`, `trace`, `setAudioStreamSpeed`, ...). It
  takes MoonLoader's AudioStream handles for the audio opcodes.
- `moonloader/lib/moonsamp.lua`, in the zip: the `moonsamp_run` runner both
  libs use.

**Changed**

- With CLEO none of these is registered with it, so CLEO 5 keeps its own;
  text labels and FXT entries then go to CLEO's labels. Without CLEO
  moonsamp hooks CText::Get for them, with the first one.
- `newopcodes.lua` is built on `moonsamp.lua`.

## 0.9.0

MoonLoader scripts beside CLEO 5, which SAMPFUNCS does not run with, and
fixes beside CLEO 4. Checked in game with no CLEO, CLEO 4.4.4 and CLEO 5.5.0
(self-test 90 of 90 with CLEO 5).

**Added**

- CLEO 5: MoonLoader registers its SA-MP functions (moonsamp sets the CLEO
  marker CLEO 5 leaves alone), and chat commands, console commands and
  RakNet hooks run.
- CLEO.asi is found in `scripts\` and `plugins\` too, where CLEO 5.5 may
  sit; moonsamp.log names the CLEO version.

**Fixed**

- With CLEO 4, every callback (chat and console commands, RakNet hooks)
  would have crashed: CLEO 4 replaces only one of the game's two opcode
  table references, and stubs ran through the other.
- With CLEO, moonsamp no longer registers its NewOpcodes with CLEO, so
  NewOpcodes.cleo (shipped with CLEO 5) keeps its own; `newopcodes.lua`
  uses moonsamp's.

## 0.8.0

95 of NewOpcodes' opcodes, and a MoonLoader lib to call them. The in-game
check passes 22 of 22.

**Added**

- NewOpcodes (DK22Pac's CLEO plugin, 0D00-0D7F) without CLEO: matrices,
  quaternions, vectors, ped bones, car components and atomics, model alpha,
  collided entities, line of sight and colpoints, strings, memory and
  struct fields, the sun, weather, traffic lights, car lights, vehicle
  dummies, projectiles, volumes and the screen size. Drawing and the CLEO
  audio stream effects are not there yet.
- `moonloader/lib/newopcodes.lua`, in the zip: a function per opcode, named
  after it (`getCharBoneMatrix`, `getCarComponent`, ...), run through
  moonsamp's new `moonsamp_run` export.
- Unlike NewOpcodes, a bad handle or a NULL matrix gives false or zeroes
  instead of a crash, and car lights are read only on automobiles.

## 0.7.2

Opening the console no longer leaves keys held down.

**Fixed**

- Keys held when the console opens, or when a dxut edit box or list box
  takes the keyboard, are released in the game: a car coasts instead of
  driving on, and nothing stays pressed after the console closes.

## 0.7.1

The console and dxut dialogs no longer slow the game down.

**Fixed**

- The console and dxut dialogs cost a twelfth of what they did each frame
  (0.15 ms with a full console and a dialog on DXVK, from 1.8 ms): text is
  drawn from a glyph texture made once, in one draw call a frame, instead
  of D3DX laying out every string again, and only the states moonsamp
  changes are saved and put back. d3dx9_43.dll is no longer needed.

## 0.7.0

Every SA-MP 0.3.7 build and every opcode MoonLoader emits, with
SAMPFUNCS's console and dxut dialogs. The in-game self-test passes 90 of 90.

**Added**

- SA-MP 0.3.7-R1, R2, R3, R4 and R5, next to R3-1 and 0.3.DL-R1: every
  function moonsamp has works on all seven builds.
- `tools/check_builds.py` checks every address and offset moonsamp uses
  against each build's own code.
- SAMPFUNCS's console, opened with ~: moonloader.log as MoonLoader writes
  it (no script needed; scriptHelper's copies are left out), sampfuncsLog
  lines, console commands with history, Tab completion and `help`.
- The dxut* script dialogs (0B80-0BAB): buttons, checkboxes, edit boxes,
  statics, sliders and list boxes with DXUT's events. Every opcode
  MoonLoader emits is now covered.
- Every other SAMPFUNCS function (104 more): SA-MP object and
  pool pointers, object and pickup handles, listbox items, chat input and
  lines, cursor, scoreboard, game state, send rates; spawning and special
  actions; every sampSend* RPC and sync packet, stored and forced sync
  data; creating textdraws and 3D texts; script threads; CLEO's shared
  variables and getScmThreadStructNamed when CLEO is not installed.

**Fixed**

- `raknetEmulRpcReceiveBitStream` handed SA-MP the RakClientInterface
  where it needs the RakPeer 0xDDE below it, so SA-MP looked up the RPC
  on the wrong object.
- `sampGetListboxItemText` returned an empty string: MoonLoader passes a
  buffer for the text, which moonsamp now fills.

## 0.6.1

Checked against SAMPFUNCS with an in-game self-test run under both
(`test/ingame/`): every comparable value now matches.

**Fixed**

- `sampGetPlayerPing` was always 0: SA-MP only asks the server for scores
  and pings while the scoreboard is open. moonsamp asks every 3 s, as
  SAMPFUNCS keeps them current.
- `sampIsPlayerPaused` was true for players not streamed in.
- `sampGetCharHandleBySampPlayerId` gives no handle for the local player, as
  SAMPFUNCS does.
- `sampGetPlayerAnimationId` uses SA-MP's animation numbering (your own from
  SA-MP's current animation, other players' from their sync), not GTA's.
- Textdraw colours are ARGB to scripts (SA-MP keeps ABGR), in getters and
  setters.
- Unimplemented functions with more than 8 results no longer read a stale
  pointer as a string (`sampGet3dTextInfoById` crashed the script that way).

**Added**

- `sampGetPlayerScore`, `sampIsPlayerNpc`, `sampGetCarHandleBySampVehicleId`,
  `sampGetStreamedOutPlayerPos`, `sampGetCursorMode`, `sampIsChatVisible`,
  `sampIsDialogClientside`, `sampGetChatString`, `getCleoLibraryVersion`.
- `raknetGetRpcName`, `raknetGetPacketName` (names from the SAMPFUNCS SDK).
- `sampGetAnimationNameAndFile`, `sampFindAnimationIdByNameAndFile`.
- `sampGet3dTextInfoById`; textdraw align, proportional, style, shadow,
  outline and model getters.

## 0.5.0

- Chat colours: `sampAddChatMessage` colours are converted for SA-MP, which
  takes RGBA. Every colour but white came out wrong in 0.4.9 (pink showed as
  green).
- `moonsamp.log` never grows past 1 MB. When it would, it starts over,
  keeping its first lines and a note that older lines were dropped.
- The trace no longer logs every RakNet callback, only failed ones.

## 0.4.9

First release.

**What it does**

- Runs MoonLoader's `samp*` and `raknet*` functions without SAMPFUNCS or
  CLEO. moonsamp registers the same script opcodes SAMPFUNCS does, so scripts
  run unchanged, `samp.events` included.
- Stays off when `SAMPFUNCS.asi` is in the game folder, so it can be left
  installed next to it. With `CLEO.asi` installed, it registers its opcodes
  through CLEO.
- GTA San Andreas 1.0 US, MoonLoader 026, SA-MP 0.3.7-R3-1 and 0.3.DL-R1.

**Covered**

- Chat: send, add messages, chat commands and their parameters, the chat box
  and its display mode.
- Players: connected, nickname, colour (with its alpha), ped and vehicle
  handles, health, armour, ping, paused, special action, animation, max id,
  count, local player spawned and name.
- Dialogs: show, respond, read and set the list item and editbox, close;
  client-side dialogs answered without reaching the server.
- Textdraws: exists, string, position, letter size and colour, box.
- Server name, address, gamestate, reconnect; cursor and scoreboard.
- RakNet: BitStreams, the four RPC and packet hooks, sending, emulating
  received RPCs and packets, SA-MP's string compression.
- SAMPFUNCS global variables, shared by every script; console commands
  (there is no console window: `isSampfuncsConsoleActive()` is false and
  `sampfuncsLog` writes to `moonsamp.log`).
- `getScreenResolution`, which MoonLoader routes through SAMPFUNCS once it
  is loaded.

**Not covered yet**

- SA-MP 0.3.7-R1 and R5 are recognised but get no SA-MP functions.
- Any other SAMPFUNCS opcode returns false and empty results, and is named
  once in `moonsamp.log`.

**Diagnostics**

- `moonsamp.log` next to the ASI. A file named `moonsamp.trace` in the game
  folder adds a detailed trace (see the README).
