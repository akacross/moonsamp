--[[ CLEO+ (JuniorDjjr's CLEO plugin, 0E00-0F17) for MoonLoader scripts, run
by moonsamp.asi with or without CLEO, or by CLEO+.cleo with SAMPFUNCS:

    local cp = require 'cleoplus'
    if cp.isCharReallyInAir(PLAYER_PED) then print(cp.getCharHealthPercent(PLAYER_PED)) end

A function per opcode, named after it (IS_CHAR_REALLY_IN_AIR ->
isCharReallyInAir). Opcodes with a condition return it first, then their
outputs, as MoonLoader's own functions do. Handles are script handles;
pointers are numbers. Quats and matrices take NewOpcodes' scratch ones (1 to
10) or a pointer.

Only what MoonLoader, Lua, newopcodes.lua and cleo5.lua do not already have
is here; docs/cleoplus.md names what to use for the rest. ]]
local core = require 'moonsamp'
local ffi = require 'ffi'

local M = {
    available = core.provides('CLEO+.cleo'),
    needs = 'cleoplus needs moonsamp.asi, or CLEO with CLEO+.cleo',
}

-- For tests: see moonsamp.lua.
function M._bind(fn)
    core._bind(fn)
    M.available = core.available
end

local call = core.caller(M)

local function def(name, op, inputs, outputs, cond)
    core.define(M, name, op, inputs, outputs, cond)
end

-- name, opcode, inputs, outputs, has a condition

-- cars
def('getCarAlarm',                           0x0E00, 'i', 'i')             -- (car): status
def('setCarAlarm',                           0x0E61, 'ii', '')             -- (car, status)
def('isCarScriptControlled',                 0x0E08, 'i', '', true)        -- (car)
def('markCarAsNeeded',                       0x0E09, 'i', '')              -- (car)
def('getTrailerFromCar',                     0x0E59, 'i', 'i', true)       -- (car): trailer
def('getCarFromTrailer',                     0x0E5A, 'i', 'i', true)       -- (car): tractor
def('carHorn',                               0x0E5F, 'i', '')              -- (car)
def('getCarCollisionIntensity',              0x0E65, 'i', 'f', true)       -- (car): intensity
def('getCarCollisionCoordinates',            0x0E66, 'i', 'fff')           -- (car): x, y, z
def('doesCarHavePartNode',                   0x0E82, 'ii', '', true)       -- (car, carNode)
def('getCarCollisionSurface',                0x0E90, 'i', 'i')             -- (car): surfaceType
def('getCarCollisionLighting',               0x0E91, 'i', 'f')             -- (car): lighting
def('isCarReallyInAir',                      0x0E93, 'i', '', true)        -- (car)
def('getCarProofs',                          0x0EAD, 'i', 'bbbbb')         -- (car): bullet, fire, explosion, collision, melee
def('setCarCoordinatesSimple',               0x0EB4, 'ifff', '')           -- (car, x, y, z)
def('getCarRandomSeed',                      0x0EC9, 'i', 'i')             -- (car): randomSeed
def('dontDeleteCarUntilTime',                0x0ECD, 'ii', '')             -- (car, msFromNow)
def('getTimeCarIsDead',                      0x0ECF, 'i', 'i')             -- (car): timeIsDead
def('isCarOwnedByPlayer',                    0x0EF5, 'i', '', true)        -- (car)
def('setCarOwnedByPlayer',                   0x0EF6, 'ib', '')             -- (car, ownedByPlayer)
def('getCarAnimgroup',                       0x0EF9, 'i', 'i')             -- (car): carAnimGroup
def('isCarConvertible',                      0x0EFB, 'i', '', true)        -- (car)
def('getCarValue',                           0x0EFC, 'i', 'i')             -- (car): value
def('getCarPedals',                          0x0EFD, 'i', 'ff')            -- (car): gas, brake
def('getCarWeaponDamageLastFrame',           0x0EB6, 'i', 'iif', true)     -- (car): char, weaponType, intensity

-- chars
def('isCharScriptControlled',                0x0E0A, 'i', '', true)        -- (char)
def('markCharAsNeeded',                      0x0E0B, 'i', '')              -- (char)
def('fixCharGroundBrightnessAndFadeIn',      0x0E24, 'ibbb', '')           -- (char, fixGround, fixBrightness, fadeIn)
def('setCharCoordinatesSimple',              0x0E32, 'ifff', '')           -- (char, x, y, z)
def('getCharHealthPercent',                  0x0E5C, 'i', 'f')             -- (char): healthPercent
def('getCurrentCharWeaponinfo',              0x0E83, 'i', 'u', true)       -- (char): handle
def('getCharWeaponState',                    0x0E8B, 'i', 'i')             -- (char): weaponState
def('getCharWeaponClip',                     0x0E8C, 'i', 'i')             -- (char): weaponClip
def('getCharCollisionSurface',               0x0E8E, 'i', 'i')             -- (char): surfaceType
def('getCharCollisionLighting',              0x0E8F, 'i', 'f')             -- (char): lighting
def('isCharReallyInAir',                     0x0E92, 'i', '', true)        -- (char)
def('clearCharPrimaryTasks',                 0x0E96, 'i', '')              -- (char)
def('clearCharSecondaryTasks',               0x0E97, 'i', '')              -- (char)
def('isCharOnFire',                          0x0EA4, 'i', '', true)        -- (char)
def('getClosestCopNearChar',                 0x0EA5, 'ifbbbb', 'i', true)  -- (char, radius, alive, inCar, onFoot, seenInFront): closestCop
def('getClosestCopNearPos',                  0x0EA6, 'ffffbbb', 'i', true) -- (x, y, z, radius, alive, inCar, onFoot): closestCop
def('setCharArrested',                       0x0EAA, 'i', '')              -- (char)
def('getCharPedstate',                       0x0EAB, 'i', 'i')             -- (char): pedState
def('getCharProofs',                         0x0EAC, 'i', 'bbbbb')         -- (char): bullet, fire, explosion, collision, melee
def('isCharWeaponVisibleSet',                0x0EAF, 'i', '', true)        -- (char)
def('getCharStatId',                         0x0EB1, 'i', 'i')             -- (char): pedStat
def('getCharRandomSeed',                     0x0EC8, 'i', 'i')             -- (char): randomSeed
def('getCharMoveState',                      0x0ECB, 'i', 'i')             -- (char): moveState
def('dontDeleteCharUntilTime',               0x0ECC, 'ii', '')             -- (char, msFromNow)
def('getTimeCharIsDead',                     0x0ECE, 'i', 'i')             -- (char): timeIsDead
def('getCharFear',                           0x0EFA, 'i', 'i')             -- (char): fear
def('isCharDoingTaskId',                     0x0E42, 'ii', '', true)       -- (char, taskId)
def('getCharTaskPointerById',                0x0E43, 'ii', 'u', true)      -- (char, taskId): address
def('getCharSimplestActiveTask',             0x0EFF, 'i', 'iu', true)      -- (char): taskId, address
def('getCharKillTargetChar',                 0x0E44, 'i', 'i', true)       -- (char): killTarget
def('isCharUsingGun',                        0x0E46, 'i', '', true)        -- (char)
def('isCharFighting',                        0x0E47, 'i', '', true)        -- (char)
def('isCharFallenOnGround',                  0x0E48, 'i', '', true)        -- (char)
def('isCharEnteringAnyCar',                  0x0E49, 'i', '', true)        -- (char)
def('isCharExitingAnyCar',                   0x0E4A, 'i', '', true)        -- (char)
def('isCharPlayingAnyScriptAnimation',       0x0E4B, 'ib', '', true)       -- (char, includeAnims)
def('isCharDoingAnyImportantTask',           0x0E4C, 'ib', '', true)       -- (char, includeAnims)
def('getCharDamageLastFrame',                0x0EB5, 'i', 'uiif', true)    -- (char): entity, weaponType, bodyPart, intensity
def('setCharIgnoreDamageAnims',              0x0ED9, 'ib', '')             -- (char, state)

-- objects and car generators
def('isObjectScriptControlled',              0x0E0C, 'i', '', true)        -- (object)
def('markObjectAsNeeded',                    0x0E0D, 'i', '')              -- (object)
def('createObjectNoSave',                    0x0E01, 'ifffbb', 'i')        -- (modelId, x, y, z, useOffset, useGround): handle
def('getObjectCentreOfMassToBaseOfModel',    0x0E71, 'i', 'f')             -- (object): distance
def('isObjectReallyInAir',                   0x0E94, 'i', '', true)        -- (object)
def('simulateObjectDamage',                  0x0E95, 'ifi', '')            -- (object, damage, weaponType)
def('getObjectProofs',                       0x0EAE, 'i', 'bbbbb')         -- (object): bullet, fire, explosion, collision, melee
def('getObjectRandomSeed',                   0x0ECA, 'i', 'i')             -- (object): randomSeed
def('setCarGeneratorNoSave',                 0x0E02, 'i', '')              -- (carGenerator)

-- the world and the game
def('getNextWeather',                        0x0E04, '', 'i')              -- (): type
def('setNextWeather',                        0x0E05, 'i', '')              -- (type)
def('getRainIntensity',                      0x0E06, '', 'f')              -- (): intensity
def('setRainIntensity',                      0x0E07, 'f', '')              -- (intensity)
def('getForcedWeather',                      0x0EB0, '', 'i')              -- (): weather
def('getDayNightBalance',                    0x0E6C, '', 'f')              -- (): intensity
def('getUnderwaterness',                     0x0E6D, '', 'f')              -- (): intensity
def('isOnMission',                           0x0E1D, '', '', true)         -- ()
def('setOnMission',                          0x0F16, 'b', '')              -- (status)
def('isOnCutscene',                          0x0E25, '', '', true)         -- ()
def('isOnScriptedCutscene',                  0x0EB7, '', '', true)         -- ()
def('isRadarVisible',                        0x0EB8, '', '', true)         -- ()
def('isHudVisible',                          0x0EB9, '', '', true)         -- ()
def('isCheatActive',                         0x0E5D, 'i', '', true)        -- (cheat)
def('passTime',                              0x0EBB, 'i', '')              -- (minutes)
def('getFadeAlpha',                          0x0EC7, '', 'f')              -- (): alpha
def('getFixedXyAspectRatio',                 0x0E0F, 'ff', 'ff')           -- (x, y): x, y
def('getCurrentSaveSlot',                    0x0E2C, '', 'i')              -- (): slot
def('isGameFirstStart',                      0x0E2D, '', '', true)         -- ()

-- drawing: queued for a draw event and drawn there once, so call it every frame

--[[ Draw events: 0 before drawing, 1 after drawing, 2 before the HUD, 3 after
it, 4 before the radar, 5 after it, 6 before the radar overlay, 7 after it, 8
before the blips, 9 after them, 10 after the fade. Positions and sizes are in
640x448 units. A texture is an RwTexture pointer, from newopcodes.lua's
loadTextureFrom*File or findTextureInTxd*, or 0 for none. A mask is a
pointer to x, y floats, drawn as a triangle strip. Needs moonsamp 0.13.0. ]]
def('drawTexturePlus',                       0x0E1E, 'iiffffffbiiiiii', '') -- (texture, drawEvent, posX, posY, sizeX, sizeY, angle, depth, fixAr, maskVertCount, maskVertArray, red, green, blue, alpha)
def('drawString',                            0x0E62, 'siffffbi', '')       -- (text, drawEvent, posX, posY, sizeX, sizeY, fixAr, font)
def('drawStringExt',                         0x0E63, 'siffffbibifbiiiiiiiiiibiiii', '') -- (text, drawEvent, posX, posY, sizeX, sizeY, fixAr, font, prop, align, wrap, justify, red, green, blue, alpha, edge, shadow, dropRed, dropGreen, dropBlue, dropAlpha, background, backRed, backGreen, backBlue, backAlpha)
def('getTextureFromSprite',                  0x0E3C, 'i', 'u')             -- (spriteSlot): rwTexture, of a sprite from MoonLoader's loadSprite

-- pickups (MoonLoader v.027 has its own: getAllPickups and the rest)
def('getPickupThisCoord',                    0x0E33, 'fffb', 'i', true)    -- (x, y, z, onlyValid): handle
def('getPickupModel',                        0x0E34, 'i', 'i', true)       -- (pickup): modelId
def('getPickupPointer',                      0x0E38, 'i', 'u', true)       -- (pickup): pointer
def('getPickupType',                         0x0E39, 'i', 'i')             -- (pickup): type

-- input
def('isButtonJustPressed',                   0x0E3E, 'ii', '', true)       -- (pad, buttonId)
def('isAimButtonPressed',                    0x0E67, 'i', '', true)        -- (pad)
def('isAnyFireButtonPressed',                0x0E8D, 'i', '', true)        -- (pad)
def('isSelectMenuJustPressed',               0x0E6E, '', '', true)         -- ()
def('getTimeNotTouchingPad',                 0x0F13, 'i', 'i')             -- (pad): timeInMs
def('getMouseSensibility',                   0x0E23, '', 'f')              -- (): sensibility
def('setCameraControl',                      0x0E60, 'b', '')              -- (state)
def('setPlayerControlPad',                   0x0E68, 'ib', '')             -- (pad, enabled)
def('setPlayerControlPadMovement',           0x0E69, 'ib', '')             -- (pad, movement)

-- weapons
def('isWeaponFireType',                      0x0E26, 'ii', '', true)       -- (weaponType, weaponFire)
def('getWeaponinfo',                         0x0E84, 'ii', 'u', true)      -- (weaponType, weaponSkill): handle
def('getWeaponinfoModels',                   0x0E85, 'i', 'ii')            -- (weaponInfo): model1, model2
def('getWeaponinfoFlags',                    0x0E86, 'i', 'i')             -- (weaponInfo): flags
def('getWeaponinfoAnimgroup',                0x0E87, 'i', 'i')             -- (weaponInfo): animGroup
def('getWeaponinfoTotalClip',                0x0E88, 'i', 'i')             -- (weaponInfo): totalClip
def('getWeaponinfoFireType',                 0x0E89, 'i', 'i')             -- (weaponInfo): fireType
def('getWeaponinfoSlot',                     0x0E8A, 'i', 'i')             -- (weaponInfo): weaponSlot

-- models
def('getModelType',                          0x0E7F, 'i', 'i')             -- (model): type
def('getModelInfo',                          0x0EF8, 'i', 'u', true)       -- (modelId): modelInfo
def('getModelPedTypeAndStat',                0x0EBA, 'i', 'ii', true)      -- (modelId): pedType, pedStat
def('requestPriorityModel',                  0x0E98, 'i', '')              -- (modelId)
def('getModelByName',                        0x0E9C, 's', 'i', true)       -- (name): modelId
def('isModelAvailableByName',                0x0E9D, 's', '', true)        -- (name)
def('getModelDoesntExistInRange',            0x0E9E, 'ii', 'i')            -- (start, end): modelId
def('removeAllUnusedModels',                 0x0E9F, '', '')               -- ()
def('removeModelIfUnused',                   0x0EA3, 'i', '')              -- (modelId)
def('getModelNamePointer',                   0x0F17, 'i', 'u')             -- (modelId): address

-- the camera
def('getCurrentCameraMode',                  0x0E64, '', 'i')              -- (): mode
def('getOffsetFromCameraInWorldCoords',      0x0EB2, 'fff', 'fff')         -- (offsetX, offsetY, offsetZ): x, y, z
def('getThirdPersonCameraTarget',            0x0F0E, 'ffff', 'ffffff')     -- (range, sourceX, sourceY, sourceZ): startX, startY, startZ, endX, endY, endZ
def('getDistanceMultiplier',                 0x0F0F, '', 'ff')             -- (): drawing, generating
def('getActiveCameraRotation',               0x0F10, '', 'fff')            -- (): x, y, z
def('getClosestWaterDistance',               0x0F11, '', 'ff')             -- (): distance, closestZ
def('getCameraStruct',                       0x0F12, '', 'uu')             -- (): cCamera, activeCCam
def('getCameraRotationInputValues',          0x0F14, '', 'ff')             -- (): x, y
def('setCameraRotationInputValues',          0x0F15, 'ff', '')             -- (x, y)

-- entities by pointer, matrices, quats, random numbers
def('getColpointCoordinates',                0x0EE1, 'i', 'fff')           -- (colPoint): x, y, z
def('getEntityCoordinates',                  0x0EEE, 'i', 'fff')           -- (address): x, y, z
def('getEntityHeading',                      0x0EEF, 'i', 'f')             -- (address): heading
def('convertDirectionToQuat',                0x0EB3, 'ifff', '')           -- (quat, x, y, z)
def('setMatrixLookDirection',                0x0F0D, 'iffffff', '')        -- (matrix, originX, originY, originZ, dirX, dirY, dirZ)
def('generateRandomIntInRangeWithSeed',      0x0EBC, 'iii', 'i')           -- (seed, min, max): randomInteger
def('generateRandomFloatInRangeWithSeed',    0x0EBD, 'iff', 'f')           -- (seed, min, max): randomFloat

-- FX: particles added to a script effect system (MoonLoader's createFxSystem and the rest)
def('getFxSystemPointer',                    0x0EBF, 'i', 'u', true)       -- (particle): address
def('addFxSystemParticle',                   0x0EC0, 'ifffffffffffff', '') -- (particle, posX, posY, posZ, velX, velY, velZ, size, brightness, r, g, b, a, lastFactor)
def('isFxSystemAvailableWithName',           0x0EC1, 's', '', true)        -- (name)

--[[ The second player: a char of the script's becomes player 2, with the
second pad. Nothing happens while the game's second player slot has a char,
and disableSecondPlayer only turns back the char setCharSecondPlayer made.
Meant for single player: SA-MP syncs only player 1. ]]
def('setCharSecondPlayer',                   0x0EA0, 'ibb', '')            -- (char, enableCamera, separateCars)
def('disableSecondPlayer',                   0x0EA1, 'b', '')              -- (restoreCamera)
def('fixTwoPlayersSeparatedCars',            0x0EA2, 'b', '')              -- (fix): share a car when near, as CLEO+ does each frame

-- MoonLoader's loadSprite keeps each script's textures in a map of its own,
-- script -> vector; the game's sprite slots hold them only while it draws.
-- The map, its tree offset and the script id field are read off MoonLoader's
-- code once; on a build where that fails the opcode runs instead.
local spriteMap
local function findSpriteMap()
    if spriteMap ~= nil then return spriteMap end
    spriteMap = false
    local ok, base = pcall(function() return ffi.C.GetModuleHandleA('MoonLoader.asi') end)
    if not ok or base == nil or type(thisScript) ~= 'function' then return false end
    local b = ffi.cast('uint8_t *', base)
    local function u32(p) return tonumber(ffi.cast('uint32_t *', p)[0]) end
    local function rel(p) return p + 4 + ffi.cast('int32_t *', p)[0] end
    local pe = u32(b + 0x3C)
    local sec = b + pe + 24 + ffi.cast('uint16_t *', b + pe + 20)[0]
    local start = b + u32(sec + 12)
    local text = ffi.string(start, u32(sec + 8))
    -- loadSprite: push 38Fh; push [edi+114h]; call; ...; push eax; push edi; call manager; mov ecx, eax; call add
    local getter, add = text:match('h\143\3%z%z\255\183....\232....\139\6\131\196\8%[\133\192t.PW\232()....\139\200\232()....')
    if not getter then return false end
    getter, add = rel(start + getter - 1), rel(start + add - 1)
    local map = ffi.string(getter, 0xC0):match('\184(....)d\137\13%z%z%z%z')
    local tree = ffi.string(add, 7):match('^\131\236\12S\139\89(.)')
    local id, again = text:match('\139\135(....)\137F\4'), select(2, text:gsub('\139\135....\137F\4', ''))
    if not map or not tree or not id or again ~= 1 then return false end
    local function le(str) return str:byte(1) + str:byte(2) * 256 + str:byte(3) * 65536 + str:byte(4) * 16777216 end
    spriteMap = { at = le(map) + tree:byte(), id = le(id) }
    return spriteMap
end

-- The texture of this script's sprite id, 0 for none; nil without the map.
local function spriteTexture(id)
    local t = findSpriteMap()
    if not t then return nil end
    local me = thisScript().id
    local head = ffi.cast('uint8_t **', t.at)[0]
    if head == nil then return 0 end
    local stack = { ffi.cast('uint8_t **', head + 4)[0] }
    while #stack > 0 do
        local n = table.remove(stack)
        if n ~= nil and n[0xD] == 0 then
            local key = ffi.cast('uint8_t **', n + 0x10)[0]
            if key ~= nil and ffi.cast('int32_t *', key + t.id)[0] == me then
                local v = ffi.cast('uint32_t **', n + 0x14)
                local count = tonumber(v[1] - v[0])
                return id >= 1 and id <= count and tonumber(v[0][id - 1]) or 0
            end
            stack[#stack + 1] = ffi.cast('uint8_t **', n)[0]
            stack[#stack + 1] = ffi.cast('uint8_t **', n + 8)[0]
        end
    end
    return 0
end

local spriteOpcode = M.getTextureFromSprite
M.getTextureFromSprite = function(id)
    return spriteTexture(id) or spriteOpcode(id)
end

-- script events: callbacks, run from this script's own thread on its next frame

--[[ CLEO+ runs an event's label inside the game's call. A Lua callback can't
run there, so moonsamp.asi queues the event and the callbacks run from a
thread of this script, once a frame. A deleted entity is gone by then: its
handle and model come with the event. A create deleted again within the
frame is left out. A callback that errors is reported and the rest still
run. `toggle` false takes `fn` off again. Needs moonsamp 0.13.0. ]]
pcall(ffi.cdef, 'int moonsamp_events_want(int type); int moonsamp_events(uint32_t *cursor, int32_t *out, int max);')
local events
do
    local ok, lib = pcall(ffi.load, 'moonsamp.asi')
    if ok and core.runner == 'moonsamp' and pcall(function() return lib.moonsamp_events end) then
        events = { want = lib.moonsamp_events_want, drain = lib.moonsamp_events }
    end
end

local EV_MAX, EV_INTS = 64, 8
local evbuf, cursor = ffi.new('int32_t[?]', EV_MAX * EV_INTS), ffi.new('uint32_t[1]')
local evbits = ffi.new('union { float f; int32_t i; }')
local handlers, since, started = {}, {}, false
local DELETES = { [0x0ED2] = true, [0x0ED4] = true, [0x0ED6] = true }
local CREATES = { [0x0ED3] = true, [0x0ED5] = true, [0x0ED7] = true }

local function float(i) evbits.i = i; return tonumber(evbits.f) end

local ARGS = {
    [0x0ED8] = function(v) return true end,
    [0x0EDE] = function(v) return v[1], v[2] % 4294967296, v[3], v[4], float(v[5]) end,
    [0x0EDF] = function(v) return v[1], v[2], v[3], float(v[4]) end,
    [0x0EE0] = function(v) return v[1], v[2], v[4], float(v[5]), float(v[6]), float(v[7]), v[3] % 256, math.floor(v[3] / 256) end,
}
local function pool_args(v) return v[1], v[2] end

local function pump()
    if not events then return end
    local batch = {}
    repeat
        local n = events.drain(cursor, evbuf, EV_MAX)
        local after = cursor[0]
        for k = 0, n - 1 do
            local b, v = k * EV_INTS, {}
            for j = 1, EV_INTS - 1 do v[j] = evbuf[b + j] end
            batch[#batch + 1] = { type = evbuf[b], seq = after - (n - k), v = v }
        end
    until n < EV_MAX
    local gone = {}
    for i = #batch, 1, -1 do
        local e = batch[i]
        if DELETES[e.type] then gone[e.type .. ':' .. e.v[1]] = true
        elseif CREATES[e.type] and gone[(e.type - 1) .. ':' .. e.v[1]] then e.skip = true end
    end
    for _, e in ipairs(batch) do
        local list = handlers[e.type]
        if e.type == 0 then
            print(('[cleoplus] %d script events were lost: this script fell behind'):format(e.v[1]))
        elseif list and #list > 0 and not e.skip and (e.seq - since[e.type]) % 4294967296 < 2147483648 then
            local args = { (ARGS[e.type] or pool_args)(e.v) }
            for _, fn in ipairs({ unpack(list) }) do
                local ok, err = pcall(fn, unpack(args))
                if not ok then print('[cleoplus] script event callback: ' .. tostring(err)) end
            end
        end
    end
end

local function set_event(op, toggle, fn)
    if not events then error('script events need moonsamp.asi 0.13.0 or newer', 3) end
    if type(fn) ~= 'function' then error('a function expected', 3) end
    local list = handlers[op] or {}
    handlers[op] = list
    for i = #list, 1, -1 do if list[i] == fn then table.remove(list, i) end end
    if not toggle then return end
    local at = events.want(op)
    if at < 0 then error(('no script event %04X'):format(op), 3) end
    if not started then
        started, cursor[0] = true, at
        if lua_thread then
            lua_thread.create(function() while true do wait(0) pump() end end)
        end
    end
    if #list == 0 then since[op] = at % 4294967296 end
    list[#list + 1] = fn
end

-- For tests: functions with moonsamp_events_want's and moonsamp_events' signatures, and the pump.
function M._bindEvents(want, drain)
    events = want and { want = want, drain = drain } or nil
    handlers, since, started = {}, {}, false
end
M._pumpEvents = pump

-- (toggle, fn): fn(char, model) for a char that appears
function M.setScriptEventCharCreate(toggle, fn) return set_event(0x0ED3, toggle, fn) end
-- (toggle, fn): fn(char, model) for a char that was deleted
function M.setScriptEventCharDelete(toggle, fn) return set_event(0x0ED2, toggle, fn) end
-- (toggle, fn): fn(car, model) for a car that appears
function M.setScriptEventCarCreate(toggle, fn) return set_event(0x0ED5, toggle, fn) end
-- (toggle, fn): fn(car, model) for a car that was deleted
function M.setScriptEventCarDelete(toggle, fn) return set_event(0x0ED4, toggle, fn) end
-- (toggle, fn): fn(object, model) for an object that appears
function M.setScriptEventObjectCreate(toggle, fn) return set_event(0x0ED7, toggle, fn) end
-- (toggle, fn): fn(object, model) for an object that was deleted
function M.setScriptEventObjectDelete(toggle, fn) return set_event(0x0ED6, toggle, fn) end
-- (toggle, fn): fn(justPaused) when the pause menu opens
function M.setScriptEventOnMenu(toggle, fn) return set_event(0x0ED8, toggle, fn) end
-- (toggle, fn): fn(char, entity, weaponType, bodyPart, intensity) for each hit; entity is a pointer
function M.setScriptEventCharDamage(toggle, fn) return set_event(0x0EDE, toggle, fn) end
-- (toggle, fn): fn(car, char, weaponType, intensity) for each weapon hit; char is -1 when none
function M.setScriptEventCarWeaponDamage(toggle, fn) return set_event(0x0EDF, toggle, fn) end
-- (toggle, fn): fn(owner, victim, weaponType, x, y, z, ownerType, victimType) for each bullet that hits;
-- a handle is -1 when there is none or it is a building; types are 0 none, 1 building, 2 car, 3 char, 4 object
function M.setScriptEventBulletImpact(toggle, fn) return set_event(0x0EE0, toggle, fn) end

-- CLEO blips: radar and map blips outside the game's list, with any texture and alpha

--[[ The sprite is a radar sprite id, -n for the script's sprite slot n
(LOAD_SPRITE), or an RwTexture pointer. A blip stays until it is removed or
the game restarts; the ones a script made go when it ends. Needs moonsamp
0.13.0. ]]
local my_blips, blip_guard = {}, nil

-- (rwTextureOrRadarSprite, x, y, short, red, green, blue, alpha): handle, 0 when there are 1000 already
function M.addCleoBlip(sprite, x, y, short, r, g, b, a)
    local h = call(0x0E2A, 'iffbiiii', 'u', false, sprite, x, y, short, r, g, b, a)
    if h ~= 0 then
        my_blips[h] = true
        blip_guard = blip_guard or ffi.gc(ffi.new('char[1]'), function()
            for k in pairs(my_blips) do call(0x0E2B, 'i', '', false, k) end
        end)
    end
    return h
end

-- (handle)
function M.removeCleoBlip(handle)
    my_blips[handle] = nil
    return call(0x0E2B, 'i', '', false, handle)
end

-- render objects: a model drawn on a char's bone or on an object

--[[ The model must be loaded (`requestModel`, `loadAllModelsNow`); with
it or the owner missing the handle is 0. The FromSpecial ones take a
special model (`loadSpecialModel`) instead. A render object goes when its
owner does, when it is deleted, when the game restarts, or when the script
that made it ends. Needs moonsamp 0.13.0. ]]
local my_objects, object_guard = {}, nil

local function keep(h)
    if h ~= 0 then
        my_objects[h] = true
        object_guard = object_guard or ffi.gc(ffi.new('char[1]'), function()
            for k in pairs(my_objects) do call(0x0E2F, 'i', '', false, k) end
        end)
    end
    return h
end

-- (char, model, bone, x, y, z, rx, ry, rz): handle
function M.createRenderObjectToCharBone(char, model, bone, x, y, z, rx, ry, rz)
    return keep(call(0x0E2E, 'iiiffffff', 'i', false, char, model, bone, x, y, z, rx, ry, rz))
end

-- (object, model, x, y, z, rx, ry, rz): handle
function M.createRenderObjectToObject(object, model, x, y, z, rx, ry, rz)
    return keep(call(0x0F03, 'iiffffff', 'i', false, object, model, x, y, z, rx, ry, rz))
end

-- (char, specialModel, bone, x, y, z, rx, ry, rz): handle
function M.createRenderObjectToCharBoneFromSpecial(char, specialModel, bone, x, y, z, rx, ry, rz)
    return keep(call(0x0F02, 'iiiffffff', 'i', false, char, specialModel, bone, x, y, z, rx, ry, rz))
end

-- (object, specialModel, x, y, z, rx, ry, rz): handle
function M.createRenderObjectToObjectFromSpecial(object, specialModel, x, y, z, rx, ry, rz)
    return keep(call(0x0F04, 'iiffffff', 'i', false, object, specialModel, x, y, z, rx, ry, rz))
end

-- (handle)
function M.deleteRenderObject(handle)
    my_objects[handle] = nil
    return call(0x0E2F, 'i', '', false, handle)
end

def('setRenderObjectAutoHide',               0x0E30, 'ibbb', '')           -- (handle, dead, weapon, car): hidden while the owner is dead, holds a weapon or is in a car
def('setRenderObjectVisible',                0x0E31, 'ib', '')             -- (handle, visible)
def('setRenderObjectPosition',               0x0E35, 'ifff', '')           -- (handle, x, y, z): the offset from the bone or object
def('setRenderObjectRotation',               0x0E36, 'ifff', '')           -- (handle, x, y, z): degrees about X, Y and Z
def('setRenderObjectScale',                  0x0E37, 'ifff', '')           -- (handle, x, y, z)
def('setRenderObjectDistortion',             0x0E3A, 'iffff', '')          -- (handle, a, b, c, d): CLEO+ writes them to the matrix's at.x, at.z, pos.x and pos.y

-- special models and characters: models read from files, not the model list

--[[ A special model is a DFF and TXD read from the game folder, named
without their extensions, for the FromSpecial render objects. A special
character is a ped DFF from the special models in gta3.img loaded into a
model id (`loadAllModelsNow` loads it); an id with no model gets one. A
script's special models and characters go when it ends. Needs moonsamp
0.13.0. ]]
local my_specials, my_chars, special_guard = {}, {}, nil

local function guard_specials()
    special_guard = special_guard or ffi.gc(ffi.new('char[1]'), function()
        for k in pairs(my_specials) do call(0x0F01, 'i', '', false, k) end
        for id in pairs(my_chars) do call(0x0E9B, 'i', '', false, id) end
    end)
end

-- (dff, txd): ok, specialModel
function M.loadSpecialModel(dff, txd)
    local ok, h = call(0x0F00, 'ss', 'i', true, dff, txd)
    if ok then
        my_specials[h] = true
        guard_specials()
    end
    return ok, h
end

-- (specialModel)
function M.removeSpecialModel(specialModel)
    my_specials[specialModel] = nil
    return call(0x0F01, 'i', '', false, specialModel)
end

def('getSpecialModelData',                   0x0F05, 'i', 'iii')           -- (specialModel): 0, 0, -1 for a bad handle

-- (id, name)
function M.loadSpecialCharacterForId(id, name)
    my_chars[id] = true
    guard_specials()
    return call(0x0E9A, 'is', '', false, id, name)
end

-- (id)
function M.unloadSpecialCharacterFromId(id)
    my_chars[id] = nil
    return call(0x0E9B, 'i', '', false, id)
end

-- easing and noise: plain math, so computed here, not by an opcode

local pi, sin, cos, sqrt, floor = math.pi, math.sin, math.cos, math.sqrt, math.floor
local band = bit.band

local function bounce_out(k)
    if k < 1 / 2.75 then return 7.5625 * k * k
    elseif k < 2 / 2.75 then k = k - 1.5 / 2.75; return 7.5625 * k * k + 0.75
    elseif k < 2.5 / 2.75 then k = k - 2.25 / 2.75; return 7.5625 * k * k + 0.9375 end
    k = k - 2.625 / 2.75
    return 7.5625 * k * k + 0.984375
end

--[[ Tween.js's easings (MIT), as CLEO+ has them, with its slips fixed: bounce
out returned 0, quintic out overshot and in-out lost its first half, elastic
missed 0 and 1 at the ends. ]]
local ease = {
    [1] = { function(k) return k * k end, function(k) return k * (2 - k) end,
            function(k) k = k * 2; if k < 1 then return 0.5 * k * k end k = k - 1; return -0.5 * (k * (k - 2) - 1) end },
    [2] = { function(k) return k * k * k end, function(k) k = k - 1; return 1 + k * k * k end,
            function(k) k = k * 2; if k < 1 then return 0.5 * k * k * k end k = k - 2; return 0.5 * (k * k * k + 2) end },
    [3] = { function(k) return k * k * k * k end, function(k) k = k - 1; return 1 - k * k * k * k end,
            function(k) k = k * 2; if k < 1 then return 0.5 * k ^ 4 end k = k - 2; return -0.5 * (k ^ 4 - 2) end },
    [4] = { function(k) return k ^ 5 end, function(k) k = k - 1; return 1 + k ^ 5 end,
            function(k) k = k * 2; if k < 1 then return 0.5 * k ^ 5 end k = k - 2; return 0.5 * (k ^ 5 + 2) end },
    [5] = { function(k) return 1 - cos(k * pi / 2) end, function(k) return sin(k * pi / 2) end,
            function(k) return 0.5 * (1 - cos(pi * k)) end },
    [6] = { function(k) return k == 0 and 0 or 1024 ^ (k - 1) end,
            function(k) return k == 1 and 1 or 1 - 2 ^ (-10 * k) end,
            function(k)
                if k == 0 or k == 1 then return k end
                k = k * 2
                if k < 1 then return 0.5 * 1024 ^ (k - 1) end
                return 0.5 * (2 - 2 ^ (-10 * (k - 1)))
            end },
    [7] = { function(k) return 1 - sqrt(1 - k * k) end, function(k) k = k - 1; return sqrt(1 - k * k) end,
            function(k) k = k * 2; if k < 1 then return -0.5 * (sqrt(1 - k * k) - 1) end k = k - 2; return 0.5 * (sqrt(1 - k * k) + 1) end },
    [8] = { function(k) if k == 0 or k == 1 then return k end k = k - 1; return -(2 ^ (10 * k)) * sin((k - 0.1) * 2 * pi / 0.4) end,
            function(k) if k == 0 or k == 1 then return k end return 2 ^ (-10 * k) * sin((k - 0.1) * 2 * pi / 0.4) + 1 end,
            function(k)
                if k == 0 or k == 1 then return k end
                k = k * 2 - 1
                if k < 0 then return -0.5 * 2 ^ (10 * k) * sin((k - 0.1) * 2 * pi / 0.4) end
                return 2 ^ (-10 * k) * sin((k - 0.1) * 2 * pi / 0.4) * 0.5 + 1
            end },
    [9] = { function(k) local s = 1.70158; return k * k * ((s + 1) * k - s) end,
            function(k) local s = 1.70158; k = k - 1; return k * k * ((s + 1) * k + s) + 1 end,
            function(k)
                local s = 2.5949095
                k = k * 2
                if k < 1 then return 0.5 * (k * k * ((s + 1) * k - s)) end
                k = k - 2
                return 0.5 * (k * k * ((s + 1) * k + s) + 2)
            end },
    [10] = { function(k) return 1 - bounce_out(1 - k) end, bounce_out,
             function(k) if k < 0.5 then return (1 - bounce_out(1 - k * 2)) * 0.5 end return bounce_out(k * 2 - 1) * 0.5 + 0.5 end },
}

--[[ Modes 1-10: quadratic, cubic, quartic, quintic, sinusoidal, exponential,
circular, elastic, back, bounce; any other is linear. Ways: 0 in, 1 out, 2
in-out. ]]
-- (k, mode, way): result
function M.ease(k, mode, way)
    local m = ease[mode]
    local f = m and m[(way or 0) + 1]
    if not m then return k end
    return f and f(k) or 0
end

--[[ Sebastien Rombauts' SimplexNoise (MIT), as CLEO+ ships it. ]]
local perm = {
    151, 160, 137, 91, 90, 15, 131, 13, 201, 95, 96, 53, 194, 233, 7, 225, 140, 36, 103, 30, 69, 142, 8, 99, 37,
    240, 21, 10, 23, 190, 6, 148, 247, 120, 234, 75, 0, 26, 197, 62, 94, 252, 219, 203, 117, 35, 11, 32, 57, 177,
    33, 88, 237, 149, 56, 87, 174, 20, 125, 136, 171, 168, 68, 175, 74, 165, 71, 134, 139, 48, 27, 166, 77, 146,
    158, 231, 83, 111, 229, 122, 60, 211, 133, 230, 220, 105, 92, 41, 55, 46, 245, 40, 244, 102, 143, 54, 65, 25,
    63, 161, 1, 216, 80, 73, 209, 76, 132, 187, 208, 89, 18, 169, 200, 196, 135, 130, 116, 188, 159, 86, 164, 100,
    109, 198, 173, 186, 3, 64, 52, 217, 226, 250, 124, 123, 5, 202, 38, 147, 118, 126, 255, 82, 85, 212, 207, 206,
    59, 227, 47, 16, 58, 17, 182, 189, 28, 42, 223, 183, 170, 213, 119, 248, 152, 2, 44, 154, 163, 70, 221, 153,
    101, 155, 167, 43, 172, 9, 129, 22, 39, 253, 19, 98, 108, 110, 79, 113, 224, 232, 178, 185, 112, 104, 218, 246,
    97, 228, 251, 34, 242, 193, 238, 210, 144, 12, 191, 179, 162, 241, 81, 51, 145, 235, 249, 14, 239, 107, 49,
    192, 214, 31, 181, 199, 106, 157, 184, 84, 204, 176, 115, 121, 50, 45, 127, 4, 150, 254, 138, 236, 205, 93,
    222, 114, 67, 29, 24, 72, 243, 141, 128, 195, 78, 66, 215, 61, 156, 180,
}
local function hash(i) return perm[i % 256 + 1] end

local function grad1(h, x)
    h = band(h, 15)
    local g = 1 + band(h, 7)
    if band(h, 8) ~= 0 then g = -g end
    return g * x
end

local function grad2(h, x, y)
    h = band(h, 63)
    local u, v = h < 4 and x or y, h < 4 and y or x
    return (band(h, 1) ~= 0 and -u or u) + (band(h, 2) ~= 0 and -2 * v or 2 * v)
end

local function grad3(h, x, y, z)
    h = band(h, 15)
    local u = h < 8 and x or y
    local v = h < 4 and y or ((h == 12 or h == 14) and x or z)
    return (band(h, 1) ~= 0 and -u or u) + (band(h, 2) ~= 0 and -v or v)
end

local function corner2(t, h, x, y)
    if t < 0 then return 0 end
    t = t * t
    return t * t * grad2(h, x, y)
end

local function corner3(t, h, x, y, z)
    if t < 0 then return 0 end
    t = t * t
    return t * t * grad3(h, x, y, z)
end

local function noise1(x)
    local i0 = floor(x)
    local x0 = x - i0
    local x1 = x0 - 1
    local t0, t1 = 1 - x0 * x0, 1 - x1 * x1
    t0, t1 = t0 * t0, t1 * t1
    return 0.395 * (t0 * t0 * grad1(hash(i0), x0) + t1 * t1 * grad1(hash(i0 + 1), x1))
end

local function noise2(x, y)
    local F2, G2 = 0.366025403, 0.211324865
    local s = (x + y) * F2
    local i, j = floor(x + s), floor(y + s)
    local t = (i + j) * G2
    local x0, y0 = x - (i - t), y - (j - t)
    local i1, j1 = 0, 1
    if x0 > y0 then i1, j1 = 1, 0 end
    local x1, y1 = x0 - i1 + G2, y0 - j1 + G2
    local x2, y2 = x0 - 1 + 2 * G2, y0 - 1 + 2 * G2
    return 45.23065 * (corner2(0.5 - x0 * x0 - y0 * y0, hash(i + hash(j)), x0, y0)
        + corner2(0.5 - x1 * x1 - y1 * y1, hash(i + i1 + hash(j + j1)), x1, y1)
        + corner2(0.5 - x2 * x2 - y2 * y2, hash(i + 1 + hash(j + 1)), x2, y2))
end

local function noise3(x, y, z)
    local G3 = 1 / 6
    local s = (x + y + z) / 3
    local i, j, k = floor(x + s), floor(y + s), floor(z + s)
    local t = (i + j + k) * G3
    local x0, y0, z0 = x - (i - t), y - (j - t), z - (k - t)
    local i1, j1, k1, i2, j2, k2
    if x0 >= y0 then
        if y0 >= z0 then i1, j1, k1, i2, j2, k2 = 1, 0, 0, 1, 1, 0
        elseif x0 >= z0 then i1, j1, k1, i2, j2, k2 = 1, 0, 0, 1, 0, 1
        else i1, j1, k1, i2, j2, k2 = 0, 0, 1, 1, 0, 1 end
    else
        if y0 < z0 then i1, j1, k1, i2, j2, k2 = 0, 0, 1, 0, 1, 1
        elseif x0 < z0 then i1, j1, k1, i2, j2, k2 = 0, 1, 0, 0, 1, 1
        else i1, j1, k1, i2, j2, k2 = 0, 1, 0, 1, 1, 0 end
    end
    local x1, y1, z1 = x0 - i1 + G3, y0 - j1 + G3, z0 - k1 + G3
    local x2, y2, z2 = x0 - i2 + 2 * G3, y0 - j2 + 2 * G3, z0 - k2 + 2 * G3
    local x3, y3, z3 = x0 - 1 + 3 * G3, y0 - 1 + 3 * G3, z0 - 1 + 3 * G3
    return 32 * (corner3(0.6 - x0 * x0 - y0 * y0 - z0 * z0, hash(i + hash(j + hash(k))), x0, y0, z0)
        + corner3(0.6 - x1 * x1 - y1 * y1 - z1 * z1, hash(i + i1 + hash(j + j1 + hash(k + k1))), x1, y1, z1)
        + corner3(0.6 - x2 * x2 - y2 * y2 - z2 * z2, hash(i + i2 + hash(j + j2 + hash(k + k2))), x2, y2, z2)
        + corner3(0.6 - x3 * x3 - y3 * y3 - z3 * z3, hash(i + 1 + hash(j + 1 + hash(k + 1))), x3, y3, z3))
end

local function fractal(noise, octaves, frequency, amplitude, lacunarity, persistence, ...)
    local out, denom, n = 0, 0, select('#', ...)
    for _ = 1, octaves do
        local a, b, c = ...
        if n == 1 then out = out + amplitude * noise(a * frequency)
        elseif n == 2 then out = out + amplitude * noise(a * frequency, b * frequency)
        else out = out + amplitude * noise(a * frequency, b * frequency, c * frequency) end
        denom = denom + amplitude
        frequency = frequency * lacunarity
        amplitude = amplitude * persistence
    end
    return denom ~= 0 and out / denom or 0
end

-- (x): result
function M.perlinNoise(x) return noise1(x) end

-- (x, octaves, frequency, amplitude, lacunarity, persistence): result
function M.perlinNoiseFractal(x, octaves, frequency, amplitude, lacunarity, persistence)
    return fractal(noise1, octaves, frequency, amplitude, lacunarity, persistence, x)
end

-- (x, y, octaves, frequency, amplitude, lacunarity, persistence): result
function M.perlinNoiseFractal2d(x, y, octaves, frequency, amplitude, lacunarity, persistence)
    return fractal(noise2, octaves, frequency, amplitude, lacunarity, persistence, x, y)
end

-- (x, y, z, octaves, frequency, amplitude, lacunarity, persistence): result
function M.perlinNoiseFractal3d(x, y, z, octaves, frequency, amplitude, lacunarity, persistence)
    return fractal(noise3, octaves, frequency, amplitude, lacunarity, persistence, x, y, z)
end

return M
