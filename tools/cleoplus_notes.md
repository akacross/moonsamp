## Left out: already in MoonLoader, Lua or the other libs

| Opcodes | Use instead |
| --- | --- |
| 0B20, 0B21 `READ/WRITE_CLIPBOARD_DATA` | `getClipboardText`, `setClipboardText` |
| 0D01-0D59 (36 opcodes CLEO+ shares with NewOpcodes) | the same opcodes in [newopcodes.lua](newopcodes.md) |
| 0E0E `GET_CURRENT_RESOLUTION` | `getScreenResolution` |
| 0E10, 0E11 `IS_MOUSE_WHEEL_UP/DOWN` | `getMousewheelDelta` |
| 0E12 `GET_VEHICLE_SUBCLASS` | newopcodes `getVehicleClassAndSubclass` |
| 0E13 `GET_ENTITY_TYPE` | newopcodes `getEntityTypeAndClass` |
| 0E14-0E1C extended char, car and object vars | a Lua table keyed by handle |
| 0E20 `IS_ON_SAMP` | `isSampLoaded`, `isSampAvailable` |
| 0E21, 0E22 `GET_AUDIO_SFX/RADIO_VOLUME` | newopcodes `getGameVolume` |
| 0E27 `GET_ANGLE_FROM_TWO_COORDS` | `getHeadingFromVector2d` |
| 0E28, 0E6A, 0EE2, 0EE3 struct writes, `MAKE_NOP` | the `memory` library, newopcodes `getStructField` / `setStructField` |
| 0E3B `GET_AUDIOSTREAM_INTERNAL` | the audio functions in newopcodes.lua and cleo5.lua take MoonLoader's AudioStream handles |
| 0E3D `IS_KEY_JUST_PRESSED` | `wasKeyPressed`, cleo5 `isKeyJustPressed` |
| 0E3F `CONVERT_3D_TO_SCREEN_2D` | `convert3DCoordsToScreen` |
| 0E40, 0E41 `GET_CURRENT_HOUR/MINUTE` | `getTimeOfDay` |
| 0E45 `FRAME_MOD`, 0E4D `RANDOM_PERCENT` | Lua (`math.random`) |
| 0E4E-0E58 local onscreen timers and counters | need an SCM variable; MoonLoader scripts have none |
| 0E5B `GET_CAR_DUMMY_COORD` | newopcodes `getVehicleDummyPosn` |
| 0E5E `CHANGE_PLAYER_MONEY` | `givePlayerMoney`, `getPlayerMoney` |
| 0E6B `GET_COLPOINT_LIGHTING` | newopcodes `getColDataLighting` |
| 0E6F, 0E70 custom scripts from a label, 0ED0 `RETURN_SCRIPT_EVENT`, 0F0A `RETURN_TIMES` | SCM labels; not for Lua |
| 0ED1 `SET_SCRIPT_EVENT_SAVE_CONFIRMATION` | SA-MP has no saving |
| 0EDA-0EDD the char, car, object and building process events, 0F0B, 0F0C before and after the game's process | they run inside the game's frame, which a queued callback can't; loop over `getAllChars`, `getAllVehicles` or `getAllObjects` after `wait(0)` |
| 0E72-0E7E, 0F06-0F09 lists | Lua tables |
| 0E80, 0E81, 0EC2-0EC6 string buffers | Lua strings |
| 0E99 `LOAD_ALL_PRIORITY_MODELS_NOW` | `loadAllModelsNow` |
| 0EA7-0EA9 `GET_ANY_CHAR/CAR/OBJECT_NO_SAVE_RECURSIVE` | `getAllChars`, `getAllVehicles`, `getAllObjects` |
| 0EBE, 0EE4-0EED `LOCATE_*_DISTANCE_TO_*` | `getDistanceBetweenCoords3d` |
| 0EF0 `GET_COORD_FROM_ANGLED_DISTANCE`, 0EF3 `LERP`, 0EF4, 0EF7 `CLAMP_*` | Lua math |
| 0EFE `GET_LOADED_LIBRARY` | `getModuleHandle` |

## With SAMPFUNCS

moonsamp stays off when SAMPFUNCS.asi is installed. cleoplus.lua then runs
its opcodes through the game's script interpreter, which reaches CLEO+.cleo's
handlers. Without CLEO+.cleo every function errors and none runs. The script
events need moonsamp, and so do the differences below.

## How some differ from CLEO+

- `ease` and the noise functions are plain Lua. `ease` modes 1-10:
  quadratic, cubic, quartic, quintic, sinusoidal, exponential, circular,
  elastic, back, bounce, any other linear; ways 0 in, 1 out, 2 in-out. `ease` fixes CLEO+'s slips:
  bounce out returned 0, quintic out overshot (1.168 at 0.3) and quintic
  in-out lost its first half, elastic missed 0 and 1 at the ends. The noise
  matches CLEO+'s SimplexNoise to within float rounding.
- The AI flags (0E44, 0E46-0E4C) walk the task trees when asked; CLEO+
  reads a copy it takes once a frame. For the player with no kill task,
  `getCharKillTargetChar` gives the ped the player targets (CLEO+ meant to,
  but never reached it).
- `setCameraControl` patches the camera's 33 mouse and stick reads as CLEO+
  does, but writes 0050FB12, the operand: CLEO+ writes 0050FB10, the start
  of the fmul there.
- `isCharReallyInAir` answers by the vehicle for a ped in one: a riding ped
  has no physics of its own, so CLEO+ calls it in the air.
- Damage (0EB5, 0EB6) counts for the frame it was taken and the next, and
  the damage hooks go in the first time a script asks for it.
- `getCurrentSaveSlot`, `isGameFirstStart` and `getModelNamePointer` hook
  the game at startup, like CLEO+.
- Script events come a frame late, from the script's own thread. Creates and
  deletes come from comparing the pools' slots each frame, not from hooks, so
  an entity made and removed within one frame is never seen. The pause menu
  event fires once as the menu opens, not every frame it is open. The bullet
  impact event gives handles, entity types and where the bullet hit, not
  entity and colpoint pointers, which are stale by the time it runs.
- The drawing opcodes take at most 256 sprites and 128 texts per draw event
  a frame; CLEO+ has no limit. What a script queues for an event that
  doesn't come that frame (the radar hidden, the menu open) is dropped, not
  drawn later. 0D7D also drops queued sprites with the texture it frees.
- CLEO blips are at most 1000; CLEO+ has no limit. A Lua script's blips go
  when the script ends; a CLEO script's stay until removed or the game
  restarts, as in CLEO+. A radar sprite id past the stock 63 draws without
  a texture instead of reading past the sprite list.
- Render objects are at most 1024; CLEO+ has no limit. Their handles are
  a slot and a count, not pointers, so a handle kept after its render
  object went (its owner deleted, or 0E2F) reaches nothing. CLEO+ frees a
  render object as its owner is destroyed; here it goes on the next frame,
  and none is drawn on a newer entity in the owner's slot. A Lua script's go
  when the script ends, and all go when the game restarts. Deleting one lets
  go of its model, which CLEO+ never does. A bone the model lacks draws
  nothing instead of reading before the bone matrices. 0E3A writes the same
  four matrix fields CLEO+ does (at.x, at.z, pos.x, pos.y).
- Special models are at most 256, with handles like the render objects'.
  Removing the last one frees its clump, atomics and all: CLEO+ destroys
  the atomic and then the clump, which destroys it again. Its TXD is shared
  by special models loaded from the same file instead of loaded over itself,
  and freed with the last of them; CLEO+ also sets the current TXD without
  saving the old one. 0E9A leaves a model that isn't a ped alone (CLEO+
  would load a ped into it) and does nothing when an id needs a new ped
  model and the ped model store is full (AddPedModel doesn't check): 278
  in the game, 319 in the one SA-MP R1 moves it to. A store moved by
  anything else counts as full. 0E9B does
  nothing for an id never loaded as a special character. 0E9E offers a
  special character's id again once it is unloaded, as CLEO+ does.
- `getTextureFromSprite` reads MoonLoader's own sprite list of the calling
  script (MoonLoader 026.5), found once in MoonLoader.asi's code: MoonLoader
  puts a script's sprites in the game's script sprites only while it draws
  them. Where that list isn't found, 0E3C reads the game's script sprites.
  A CLEO script's come from CLEO 5 when it is installed, as in CLEO+.
- 0EA0 does nothing while the second player slot holds a ped (CLEO+ also
  checks this), and 0EA1 turns back only the ped 0EA0 made, giving it its
  own vtable and ped type: CLEO+ gives any ped in the slot CPed's vtable and
  mission ped type 1. 0EA2 takes a value, as in CLEO+; Sanny lists none.
  The separate cars check runs once a frame as the game's timer updates;
  CLEO+ runs it after the scripts.
