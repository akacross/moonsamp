--[[
    CLEO+ check: what the Wine tests cannot run (tasks, streaming, weapon
    infos, the camera, line of sight, object creation), through
    moonloader/lib/cleoplus.lua.

    Copy into moonloader/tests/ and run it from the /sh menu: once you are
    spawned it writes moonloader/logs/cleoplus_check.log and unloads. It
    draws a red box and two texts top left for 3 s (CLEO+ drawing), puts
    two blips on the radar for 5 s (CLEO blips), a money bag on your head
    and over a bin for 5 s (render objects) and again from a special model,
    a special character next to you for 4 s (special characters),
    makes one object 3 m north of you and deletes it (the script events
    must see both), sets the rain and
    next weather back to what they were, and locks your movement and the
    camera for a moment. Get in a car first to check
    the car opcodes too.
]]
script_name('cleoplus_check')

local out, passed, failed = {}, 0, 0

local function fmt(v)
    if type(v) == 'number' and math.floor(v) ~= v then return string.format('%.3f', v) end
    return tostring(v)
end

local function check(label, ok, ...)
    local detail = {}
    for i = 1, select('#', ...) do detail[#detail + 1] = fmt(select(i, ...)) end
    out[#out + 1] = string.format('CHECK %-56s %s  %s', label, ok and 'ok' or 'FAIL', table.concat(detail, ', '))
    if ok then passed = passed + 1 else failed = failed + 1 end
end

local function value(label, ...)
    local parts = {}
    for i = 1, select('#', ...) do parts[#parts + 1] = fmt(select(i, ...)) end
    out[#out + 1] = string.format('VALUE %-56s %s', label, table.concat(parts, ', '))
end

local function close(a, b, eps) return type(a) == 'number' and math.abs(a - b) < (eps or 0.01) end

local function run(cp)
    local ped = PLAYER_PED
    local px, py, pz = getCharCoordinates(ped)

    -- the player
    local pct = cp.getCharHealthPercent(ped)
    check('getCharHealthPercent in 0..100+', pct > 0 and pct <= 200, pct)
    value('isCharScriptControlled(player) (the script made it)', cp.isCharScriptControlled(ped))
    value('getCharPedstate / getCharMoveState', cp.getCharPedstate(ped), cp.getCharMoveState(ped))
    check('getTimeCharIsDead alive: -1', cp.getTimeCharIsDead(ped) == -1, cp.getTimeCharIsDead(ped))
    value('getCharStatId / getCharFear', cp.getCharStatId(ped), cp.getCharFear(ped))
    value('getCharProofs', cp.getCharProofs(ped))
    check('isCharOnFire is false', not cp.isCharOnFire(ped))
    check('isCharReallyInAir on the ground (on foot or in a car): false', not cp.isCharReallyInAir(ped))
    value('getCharCollisionSurface / Lighting', cp.getCharCollisionSurface(ped), cp.getCharCollisionLighting(ped))
    check('isCharWeaponVisibleSet', cp.isCharWeaponVisibleSet(ped))
    value('getCharRandomSeed', cp.getCharRandomSeed(ped))

    -- tasks
    local ok, taskId, task = cp.getCharSimplestActiveTask(ped)
    check('getCharSimplestActiveTask has one', ok and taskId >= 0 and task ~= 0, ok, taskId, task)
    if ok then
        check('isCharDoingTaskId of that task', cp.isCharDoingTaskId(ped, taskId), taskId)
        local found, ptr = cp.getCharTaskPointerById(ped, taskId)
        check('getCharTaskPointerById finds the same task', found and ptr == task, found, ptr)
    end
    check('isCharDoingTaskId 9999 is false', not cp.isCharDoingTaskId(ped, 9999))

    -- weapons
    local wok, wi = cp.getWeaponinfo(31, 1)
    check('getWeaponinfo M4 (31)', wok and wi ~= 0, wok, wi)
    if wok then
        local m1 = cp.getWeaponinfoModels(wi)
        check('M4 model is 356', m1 == 356, m1)
        check('M4 slot is 5', cp.getWeaponinfoSlot(wi) == 5, cp.getWeaponinfoSlot(wi))
        check('M4 clip is 50', cp.getWeaponinfoTotalClip(wi) == 50, cp.getWeaponinfoTotalClip(wi))
        check('M4 fire type is instant hit (1)', cp.getWeaponinfoFireType(wi) == 1, cp.getWeaponinfoFireType(wi))
        check('isWeaponFireType(31, 1)', cp.isWeaponFireType(31, 1))
    end
    local cok, cwi = cp.getCurrentCharWeaponinfo(ped)
    check('getCurrentCharWeaponinfo', cok and cwi ~= 0, cok, cwi)
    value('getCharWeaponState / Clip', cp.getCharWeaponState(ped), cp.getCharWeaponClip(ped))

    -- models
    local mok, id = cp.getModelByName('infernus')
    check('getModelByName infernus is 411', mok and id == 411, mok, id)
    check('getModelType(411) is a vehicle (6)', cp.getModelType(411) == 6, cp.getModelType(411))
    local iok, mi = cp.getModelInfo(411)
    check('getModelInfo(411)', iok and mi ~= 0, iok, mi)
    local tok, ptype, pstat = cp.getModelPedTypeAndStat(getCharModel(ped))
    value('getModelPedTypeAndStat of the player model', tok, ptype, pstat)
    value('getModelDoesntExistInRange(1, 20000)', cp.getModelDoesntExistInRange(1, 20000))
    check('isModelAvailableByName("infernus")', cp.isModelAvailableByName('infernus') ~= nil)

    -- the world
    local rain, nextw = cp.getRainIntensity(), cp.getNextWeather()
    cp.setRainIntensity(0.25)
    check('setRainIntensity / getRainIntensity', close(cp.getRainIntensity(), 0.25), cp.getRainIntensity())
    cp.setRainIntensity(rain)
    cp.setNextWeather(nextw)
    check('getNextWeather back', cp.getNextWeather() == nextw, nextw)
    value('getForcedWeather', cp.getForcedWeather())
    value('getDayNightBalance / getUnderwaterness', cp.getDayNightBalance(), cp.getUnderwaterness())
    value('isOnMission / isOnCutscene / isOnScriptedCutscene', cp.isOnMission(), cp.isOnCutscene(), cp.isOnScriptedCutscene())
    value('isHudVisible / isRadarVisible', cp.isHudVisible(), cp.isRadarVisible())
    value('getFadeAlpha', cp.getFadeAlpha())
    value('getFixedXyAspectRatio(100, 100)', cp.getFixedXyAspectRatio(100, 100))
    value('getMouseSensibility', cp.getMouseSensibility())

    -- the camera
    local cam, ccam = cp.getCameraStruct()
    check('getCameraStruct: TheCamera', cam == 0xB6F028, cam, ccam)
    value('getCurrentCameraMode', cp.getCurrentCameraMode())
    local cx, cy, cz = cp.getOffsetFromCameraInWorldCoords(0, 0, 0)
    local ax, ay, az = getActiveCameraCoordinates()
    check('getOffsetFromCameraInWorldCoords(0,0,0) is the camera', close(cx, ax, 0.5) and close(cy, ay, 0.5), cx, cy, cz)
    value('getActiveCameraRotation', cp.getActiveCameraRotation())
    value('getCameraRotationInputValues', cp.getCameraRotationInputValues())
    value('getDistanceMultiplier', cp.getDistanceMultiplier())
    value('getClosestWaterDistance', cp.getClosestWaterDistance())
    value('getThirdPersonCameraTarget(10, player)', cp.getThirdPersonCameraTarget(10, px, py, pz))
    value('getTimeNotTouchingPad(0)', cp.getTimeNotTouchingPad(0))

    -- an object, seen by the script events too
    local made, gone, hits, cars, bullets = {}, {}, 0, 0, 0
    local function on_made(h, m) made[h] = m end
    local function on_gone(h, m) gone[h] = m end
    cp.setScriptEventObjectCreate(true, on_made)
    cp.setScriptEventObjectDelete(true, on_gone)
    cp.setScriptEventCharDamage(true, function() hits = hits + 1 end)
    cp.setScriptEventCarCreate(true, function() cars = cars + 1 end)
    cp.setScriptEventBulletImpact(true, function() bullets = bullets + 1 end)
    local obj = cp.createObjectNoSave(1337, px, py + 3, pz, true, true)
    check('createObjectNoSave 1337', obj and obj ~= -1 and doesObjectExist(obj), obj)
    if obj and obj ~= -1 and doesObjectExist(obj) then
        check('isObjectScriptControlled', cp.isObjectScriptControlled(obj))
        value('getObjectCentreOfMassToBaseOfModel', cp.getObjectCentreOfMassToBaseOfModel(obj))
        value('getObjectProofs', cp.getObjectProofs(obj))
        local _, ox, oy, oz = getObjectCoordinates(obj)
        local ex, ey, ez = cp.getEntityCoordinates(getObjectPointer(obj))
        check('getEntityCoordinates by pointer', close(ex, ox) and close(ey, oy) and close(ez, oz), ex, ey, ez)
        wait(100)
        check('setScriptEventObjectCreate: our object, model 1337', made[obj] == 1337, made[obj])
        deleteObject(obj)
        wait(100)
        check('setScriptEventObjectDelete: our object, model 1337', gone[obj] == 1337, gone[obj])
    end
    cp.setScriptEventObjectCreate(false, on_made)
    cp.setScriptEventObjectDelete(false, on_gone)
    value('char hits / cars streamed in / bullet impacts while the check ran (events)', hits, cars, bullets)

    -- drawing: a red box before the HUD and a text after it, for 3 s; look for them top left
    do
        local memory = require 'memory'
        local t0 = os.clock()
        while os.clock() - t0 < 3 do
            cp.drawTexturePlus(0, 2, 80, 60, 120, 40, 0, 0, false, 0, 0, 200, 0, 0, 160)
            cp.drawString('cleoplus draw check', 3, 30, 50, 0.5, 1.2, false, 1)
            cp.drawStringExt('~y~drawStringExt', 3, 30, 70, 0.4, 1, false, 2, true, 1, 640, false,
                255, 255, 255, 255, 0, 1, 0, 0, 0, 255, false, 0, 0, 0, 0)
            wait(0)
        end
        local site = 0x53E52B
        local target = site + 5 + memory.getint32(site + 1)
        check('drawing hooked the jump to CFont::DrawFonts', target ~= 0x71A210, ('%08X'):format(target))
        value('did a red box and two texts show top left for 3 s? (look)', 'see the screen')
    end

    -- CLEO blips: a red one 100 m north of you and a translucent green one south, for 5 s
    do
        local memory = require 'memory'
        local a = cp.addCleoBlip(0, px, py + 100, false, 255, 0, 0, 255)
        local b = cp.addCleoBlip(5, px, py - 100, false, 0, 255, 0, 120)
        check('addCleoBlip gives two handles', a ~= 0 and b ~= 0 and a ~= b, a, b)
        check('CLEO blips hooked CRadar::DrawBlips', memory.getuint8(0x58810C) == 0xE9, memory.getuint8(0x58810C))
        wait(5000)
        cp.removeCleoBlip(a)
        cp.removeCleoBlip(b)
        value('did a red square blip show north and a faint green sprite south on the radar for 5 s? (look)', 'see the radar')
    end

    -- render objects: a money bag on your head and one over a bin 3 m north of you, for 5 s
    do
        local memory = require 'memory'
        local function target(site) return site + 5 + memory.getint32(site + 1) end
        requestModel(1550)
        loadAllModelsNow()
        local bin = cp.createObjectNoSave(1337, px, py + 3, pz, true, true)
        local a = cp.createRenderObjectToCharBone(PLAYER_PED, 1550, 5, 0.1, 0, 0, 0, 0, 0)
        local b = bin and bin ~= -1 and cp.createRenderObjectToObject(bin, 1550, 0, 0, 1.5, 0, 0, 45) or 0
        check('createRenderObjectToCharBone / ToObject give two handles', a ~= 0 and b ~= 0 and a ~= b, a, b)
        check('render objects hooked CPed::Render and CEntity::Render',
            target(0x5E77FC) ~= 0x534310 and target(0x5E780A) ~= 0x534310 and target(0x5343B2) ~= 0x5342B0,
            ('%08X %08X %08X'):format(target(0x5E77FC), target(0x5E780A), target(0x5343B2)))
        check('a render object on no object: 0', cp.createRenderObjectToObject(0x7FFFFF, 1550, 0, 0, 0, 0, 0, 0) == 0)
        wait(3000)
        cp.setRenderObjectScale(a, 2, 2, 2)
        wait(2000)
        if bin and bin ~= -1 then deleteObject(bin) end
        wait(100)
        cp.deleteRenderObject(b)
        cp.deleteRenderObject(a)
        cp.deleteRenderObject(a)
        markModelAsNoLongerNeeded(1550)
        check('the bin gone, then deleting its render object and one twice: still running', true)
        value('did a money bag sit on your head (twice the size after 3 s) and float over a bin for 5 s? (look)', 'see the screen')
    end

    -- special models: the money bag's DFF and TXD copied out of gta3.img, on your head and over a bin for 4 s
    do
        local function u32(b, i) local a, c, d, e = b:byte(i, i + 3); return a + c * 256 + d * 65536 + e * 16777216 end
        local function from_img(wanted)
            local f = io.open(getGameDirectory() .. '\\models\\gta3.img', 'rb')
            if not f then return {} end
            local found, head = {}, f:read(8)
            if head and head:sub(1, 4) == 'VER2' then
                local n = u32(head, 5)
                local dir = f:read(n * 32)
                for i = 0, n - 1 do
                    local e = dir:sub(i * 32 + 1, i * 32 + 32)
                    local name = e:sub(9):match('^[^%z]*'):lower()
                    if wanted[name] then
                        f:seek('set', u32(e, 1) * 2048)
                        found[name] = f:read((e:byte(5) + e:byte(6) * 256) * 2048)
                    end
                end
            end
            f:close()
            return found
        end
        local files = from_img({ ['cj_money_bag.dff'] = true, ['cj_money_bags.txd'] = true })
        local base = 'moonloader\\tests\\cleoplus_special'
        local wrote = files['cj_money_bag.dff'] and files['cj_money_bags.txd']
        if wrote then
            for ext, name in pairs({ dff = 'cj_money_bag.dff', txd = 'cj_money_bags.txd' }) do
                local f = io.open(getGameDirectory() .. '\\' .. base .. '.' .. ext, 'wb')
                f:write(files[name])
                f:close()
            end
        end
        check('the money bag DFF and TXD copied out of gta3.img', wrote)
        local missing = cp.loadSpecialModel('moonloader\\tests\\no_such_model', base)
        check('loadSpecialModel of a DFF that is not there: false', not missing)
        local ok, sm = cp.loadSpecialModel(base, base)
        check('loadSpecialModel: ok and a handle', ok and sm ~= 0, sm)
        if ok then
            local clump, atomic, txd = cp.getSpecialModelData(sm)
            check('getSpecialModelData: a clump, an atomic, a TXD slot', clump ~= 0 and atomic ~= 0 and txd >= 0, clump, atomic, txd)
            local bin = cp.createObjectNoSave(1337, px, py + 3, pz, true, true)
            local a = cp.createRenderObjectToCharBoneFromSpecial(PLAYER_PED, sm, 5, 0.1, 0, 0, 0, 0, 0)
            local b = bin and bin ~= -1 and cp.createRenderObjectToObjectFromSpecial(bin, sm, 0, 0, 1.5, 0, 0, 0) or 0
            check('render objects from the special model: two handles', a ~= 0 and b ~= 0, a, b)
            cp.removeSpecialModel(sm)
            wait(4000)
            local c2 = cp.getSpecialModelData(sm)
            check('removed while render objects hold it: still there', c2 == clump, c2)
            cp.deleteRenderObject(a)
            if bin and bin ~= -1 then deleteObject(bin) end
            wait(100)
            check('freed with its last render object', cp.getSpecialModelData(sm) == 0)
            value('did a money bag (the special model) sit on your head and over a bin for 4 s? (look)', 'see the screen')
        end
        os.remove(getGameDirectory() .. '\\' .. base .. '.dff')
        os.remove(getGameDirectory() .. '\\' .. base .. '.txd')
    end

    -- special characters: one in the special models (SA-MP gives most a skin), in a model id with no model, next to you for 4 s
    do
        local ffi = require 'ffi'
        local memory = require 'memory'
        local key = ffi.cast('uint32_t (__cdecl *)(const char *)', 0x53CF30)
        local names = { 'andre', 'bbthin', 'bb', 'emmet', 'janitor', 'jethro', 'kendl', 'zero', 'sindaco', 'smokev', 'ryder3',
            'claude', 'sweet', 'ryder', 'smoke', 'cesar', 'ogloc', 'wuzimu', 'torino', 'jizzy', 'maddogg', 'cat', 'rose', 'paul',
            'tenpen', 'pulaski', 'hern', 'dwayne', 'forelli', 'maccer', 'truth', 'suzie', 'tbone', 'gangrl2', 'copgrl1', 'mecgrl2' }
        local name
        for _, n in ipairs(names) do
            if cp.isModelAvailableByName(n) then name = n break end
        end
        local dir = memory.getuint32(0x8E48D0)
        value('special models in the directory / a special character among them',
            dir ~= 0 and memory.getuint32(dir + 8) or -1, name or 'none')
        local _, before = cp.getModelInfo(19999)
        cp.loadSpecialCharacterForId(19999, 'no_such_char')
        local _, after = cp.getModelInfo(19999)
        check('loadSpecialCharacterForId of a name the special models lack: nothing changes', after == before)
        local id
        if name then
            local want = tonumber(key(name))
            for m = 1, 19999 do     -- an id an earlier run set up, else the first with no model
                local _, mi = cp.getModelInfo(m)
                mi = mi or 0
                if mi ~= 0 and memory.getuint32(mi + 4) == want then id = m break end
                if mi == 0 and not id then id = m end
            end
        end
        if not name then
            value('loadSpecialCharacterForId', 'skipped: no special character in the special models (SA-MP gives them skins)')
        elseif not id then
            value('loadSpecialCharacterForId', 'skipped: every model id 1-19999 has a model')
        else
            cp.loadSpecialCharacterForId(id, name)
            loadAllModelsNow()
            check(('loadSpecialCharacterForId(%d, "%s") loads'):format(id, name), hasModelLoaded(id))
            if hasModelLoaded(id) then
                local ped = createChar(4, id, px + 2, py, pz)
                wait(4000)
                deleteChar(ped)
            end
            cp.unloadSpecialCharacterFromId(id)
            value(('did %s stand next to you for 4 s? (look)'):format(name), 'see the screen')
        end
    end

    -- script sprites: the texture behind MoonLoader's loadSprite
    do
        local ffi = require 'ffi'
        loadTextureDictionary('ld_beat')
        local slot = loadSprite('cring')
        local tex = cp.getTextureFromSprite(slot)
        local name = tex ~= 0 and ffi.string(ffi.cast('const char *', tex + 0x10)) or ''
        check('getTextureFromSprite of loadSprite("cring"): that texture', name:lower() == 'cring', slot, ('%08X'):format(tex), name)
        removeTextureDictionary()
    end

    -- FX: white particles pushed up through a flare 3 m north of you for 2 s
    do
        check('isFxSystemAvailableWithName("explosion_large")', cp.isFxSystemAvailableWithName('explosion_large'))
        check('isFxSystemAvailableWithName of a name no FX has: false', not cp.isFxSystemAvailableWithName('no_such_fx'))
        local fx = createFxSystem('smoke_flare', px, py + 3, pz, 1)
        local ok, p = cp.getFxSystemPointer(fx)
        check("getFxSystemPointer of createFxSystem's handle", ok and p ~= 0, fx, ok, p and ('%08X'):format(p))
        if ok then
            playFxSystem(fx)
            for _ = 1, 120 do
                cp.addFxSystemParticle(fx, px, py + 3, pz, 0, 0, 2, 0.3, 1, 1, 1, 1, 1, 1)
                wait(0)
            end
            killFxSystemNow(fx)
            check('getFxSystemPointer after killFxSystemNow: false', not cp.getFxSystemPointer(fx))
            value('did white particles rise from a flare north of you? (look)', 'see the screen')
        end
    end

    -- the second player: a char made player 2 and back within one frame, so nothing runs in between
    do
        local memory = require 'memory'
        local base = memory.getuint32(0x56E227)
        local held = memory.getuint32(base + 0x190)
        if held ~= 0 then
            value('setCharSecondPlayer', ('skipped: the second player slot holds %08X'):format(held))
        else
            requestModel(7)
            loadAllModelsNow()
            local c = createChar(4, 7, px + 2, py, pz)
            local ptr = getCharPointer(c)
            local vt0 = memory.getuint32(ptr)
            cp.setCharSecondPlayer(c, false, false)
            local now, vt = memory.getuint32(base + 0x190), memory.getuint32(ptr)
            cp.disableSecondPlayer(false)
            local after, vt2 = memory.getuint32(base + 0x190), memory.getuint32(ptr)
            check('setCharSecondPlayer: the char is a CPlayerPed in the second player slot', now == ptr and vt == 0x86D168,
                  ('%08X %08X'):format(now, vt))
            check('disableSecondPlayer: the slot empty, the char its own kind again', after == 0 and vt2 == vt0,
                  ('%08X %08X'):format(after, vt2))
            deleteChar(c)
            markModelAsNoLongerNeeded(7)
        end
    end

    -- cops and seeded random numbers
    value('getClosestCopNearPos(player, 200)', cp.getClosestCopNearPos(px, py, pz, 200, true, true, true))
    local a = cp.generateRandomIntInRangeWithSeed(1, 0, 100)
    check('generateRandomIntInRangeWithSeed(1, 0, 100) is 41', a == 41, a)

    -- phase 2: AI flags, locks, names, save slot, damage, easing and noise
    check('isCharUsingGun standing still: false', not cp.isCharUsingGun(ped))
    check('isCharEnteringAnyCar: false', not cp.isCharEnteringAnyCar(ped))
    value('isCharDoingAnyImportantTask(player, 3)', cp.isCharDoingAnyImportantTask(ped, 3))
    value('getCharKillTargetChar(player)', cp.getCharKillTargetChar(ped))
    local namep = cp.getModelNamePointer(411)
    local name = namep ~= 0 and require('ffi').string(require('ffi').cast('const char *', namep)) or ''
    check('getModelNamePointer(411) is "infernus"', name:lower() == 'infernus', name)
    value('getCurrentSaveSlot / isGameFirstStart', cp.getCurrentSaveSlot(), cp.isGameFirstStart())
    local memory = require 'memory'
    local read0 = memory.getuint32(0x510C28)     -- another mod may point it elsewhere already
    cp.setCameraControl(false)
    local zeroed = memory.getuint32(0x510C28) ~= read0 and memory.getfloat(memory.getuint32(0x510C28)) == 0
    cp.setCameraControl(true)
    check('setCameraControl false / true patches and restores', zeroed and memory.getuint32(0x510C28) == read0,
        read0, memory.getuint32(0x510C28))
    cp.setPlayerControlPadMovement(0, false)
    wait(100)
    local locked = bit.band(memory.getuint16(0xB73458 + 0x10E), 1) ~= 0
    cp.setPlayerControlPadMovement(0, true)
    wait(100)
    check('setPlayerControlPadMovement locks and unlocks', locked and bit.band(memory.getuint16(0xB73458 + 0x10E), 1) == 0)
    value('getCharDamageLastFrame(player)', cp.getCharDamageLastFrame(ped))
    check('ease(0.5, 1, 0) is 0.25', math.abs(cp.ease(0.5, 1, 0) - 0.25) < 1e-6, cp.ease(0.5, 1, 0))
    check('perlinNoise(0.5) as CLEO+', math.abs(cp.perlinNoise(0.5) - 0.437432) < 1e-4, cp.perlinNoise(0.5))

    -- a car
    if isCharInAnyCar(ped) then
        local car = storeCarCharIsInNoSave(ped)
        value('getCarAlarm', cp.getCarAlarm(car))
        value('getCarPedals', cp.getCarPedals(car))
        value('getCarValue / getCarAnimgroup', cp.getCarValue(car), cp.getCarAnimgroup(car))
        value('isCarConvertible', cp.isCarConvertible(car))
        value('getCarProofs', cp.getCarProofs(car))
        value('getCarCollisionSurface / Lighting', cp.getCarCollisionSurface(car), cp.getCarCollisionLighting(car))
        check('isCarReallyInAir on the ground: false', not cp.isCarReallyInAir(car))
        value('getTrailerFromCar', cp.getTrailerFromCar(car))
        value('doesCarHavePartNode(car, 1)', cp.doesCarHavePartNode(car, 1))
    else
        out[#out + 1] = 'SKIP  not in a car: the car opcodes were not checked'
    end
end

function main()
    while not isPlayerPlaying(PLAYER_HANDLE) do wait(100) end
    wait(3000)
    local ok, cp = pcall(require, 'cleoplus')
    if not ok then
        out[#out + 1] = 'FAIL  require cleoplus: ' .. tostring(cp)
        failed = failed + 1
    elseif not cp.available then
        out[#out + 1] = 'FAIL  cleoplus: moonsamp.asi has no moonsamp_run'
        failed = failed + 1
    else
        local good, err = pcall(run, cp)
        if not good then
            out[#out + 1] = 'FAIL  error: ' .. tostring(err)
            failed = failed + 1
        end
    end
    table.insert(out, 1, string.format('cleoplus check: %d passed, %d failed', passed, failed))
    local f = io.open(getWorkingDirectory() .. '\\logs\\cleoplus_check.log', 'w')
    if f then
        f:write(table.concat(out, '\n'), '\n')
        f:close()
    end
    sampAddChatMessage(string.format('[cleoplus check] %d passed, %d failed: logs\\cleoplus_check.log',
        passed, failed), 0xFFFFFF)
    thisScript():unload()
end
