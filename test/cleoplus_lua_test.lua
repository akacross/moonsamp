-- moonloader/lib/cleoplus.lua under LuaJIT, with a fake moonsamp_run that
-- records each call and hands back set outputs (run.sh runs it).
package.path = arg[0]:gsub('[^/]+$', '') .. '../moonloader/lib/?.lua;' .. package.path
local ffi = require 'ffi'
local cp = require 'cleoplus'

local failed, passed = 0, 0
local function check(ok, what)
    print((ok and 'ok   ' or 'FAIL ') .. what)
    if ok then passed = passed + 1 else failed = failed + 1 end
end

local bits = ffi.new('union { float f; int32_t i; }')
local function fbits(f) bits.f = f; return bits.i end

local last, give, give_cond = {}, {}, 0
local fake = ffi.cast('int (*)(int, const char *, const int32_t *, int, int32_t *)',
    function(op, types, input, nout, out)
        last = { op = op, types = ffi.string(types), nout = nout, input = {} }
        for k = 0, #last.types - 1 do last.input[k + 1] = input[k] end
        for k = 0, nout - 1 do out[k] = give[k + 1] or 0 end
        return give_cond
    end)

check(not cp.available, 'no moonsamp.asi to load here')
cp._bind(fake)
check(cp.available, '_bind makes it available')

give, give_cond = { fbits(25) }, 0
local pct = cp.getCharHealthPercent(3)
check(last.op == 0x0E5C and last.types == 'i' and pct == 25, 'getCharHealthPercent: 0E5C, a handle in, a float out')

give, give_cond = { 0x0400 }, 1
local ok, trailer = cp.getTrailerFromCar(5)
check(ok == true and trailer == 0x0400 and last.op == 0x0E59, 'a condition comes first, then the outputs')

give, give_cond = {}, 0
check(cp.isCharReallyInAir(1) == false and last.op == 0x0E92, 'a bare condition returns a boolean')

cp.setCarAlarm(7, 2)
check(last.op == 0x0E61 and last.types == 'ii' and last.input[2] == 2, 'setCarAlarm: two ints')

cp.setRainIntensity(0.5)
check(last.op == 0x0E07 and last.input[1] == fbits(0.5), 'setRainIntensity: the float goes as its bits')

give = { 1, 0, 1, 0, 1 }
local b, f, e, c, m = cp.getCharProofs(1)
check(b == true and f == false and e == true and c == false and m == true, 'getCharProofs: five booleans')

give, give_cond = { 1000, 0x12345678 }, 1
local ok2, id, task = cp.getCharSimplestActiveTask(1)
check(ok2 and id == 1000 and task == 0x12345678, 'getCharSimplestActiveTask: an id and a pointer')

cp.drawStringExt('hi', 3, 1, 2, 3, 4, true, 1, true, 1, 640, false, 1, 2, 3, 4, 1, 0, 5, 6, 7, 8, true, 9, 10, 11, 12)
check(last.op == 0x0E63 and #last.types == 27 and last.types:sub(1, 1) == 's' and last.input[27] == 12,
      'drawStringExt: a string and 26 more')

give = { 0x8000F000 - 4294967296 }
local blip = cp.addCleoBlip(3, 10, 20, true, 255, 0, 0, 255)
check(last.op == 0x0E2A and last.types == 'iffiiiii' and blip == 0x8000F000, 'addCleoBlip: the handle unsigned')
cp.removeCleoBlip(blip)
check(last.op == 0x0E2B and last.input[1] == 0x8000F000 - 4294967296, 'removeCleoBlip passes it back')

give = { 0x10003 }
local ro = cp.createRenderObjectToCharBone(1, 1337, 5, 0, 0.1, 0, 0, 90, 0)
check(last.op == 0x0E2E and last.types == 'iiiffffff' and last.input[3] == 5 and last.input[8] == fbits(90) and ro == 0x10003,
      'createRenderObjectToCharBone: char, model, bone, offset, rotation; a handle')
cp.setRenderObjectAutoHide(ro, true, false, true)
check(last.op == 0x0E30 and last.types == 'iiii' and last.input[2] == 1 and last.input[3] == 0, 'setRenderObjectAutoHide: three flags')
cp.setRenderObjectDistortion(ro, 1, 2, 3, 4)
check(last.op == 0x0E3A and last.types == 'iffff' and last.input[5] == fbits(4), 'setRenderObjectDistortion: four floats')
give = { 0x20004 }
local ro2 = cp.createRenderObjectToObject(9, 1337, 0, 0, 1, 0, 0, 0)
check(last.op == 0x0F03 and last.types == 'iiffffff' and ro2 == 0x20004, 'createRenderObjectToObject: no bone')
cp.deleteRenderObject(ro)
check(last.op == 0x0E2F and last.input[1] == 0x10003, 'deleteRenderObject')

give, give_cond = { 0x10001 }, 1
local okm, sm = cp.loadSpecialModel('cleo\\hat', 'cleo\\hat')
check(okm and sm == 0x10001 and last.op == 0x0F00 and last.types == 'ss', 'loadSpecialModel: ok and a handle, two strings')
give, give_cond = { 0x30005 }, 0
cp.createRenderObjectToCharBoneFromSpecial(1, sm, 5, 0, 0, 0, 0, 0, 0)
check(last.op == 0x0F02 and last.types == 'iiiffffff' and last.input[2] == 0x10001, 'createRenderObjectToCharBoneFromSpecial')
cp.createRenderObjectToObjectFromSpecial(9, sm, 0, 0, 1, 0, 0, 0)
check(last.op == 0x0F04 and last.types == 'iiffffff', 'createRenderObjectToObjectFromSpecial')
give = { 0x1000, 0x2000, 7 }
local c, a, t = cp.getSpecialModelData(sm)
check(last.op == 0x0F05 and c == 0x1000 and a == 0x2000 and t == 7, 'getSpecialModelData: clump, atomic, txd')
cp.removeSpecialModel(sm)
check(last.op == 0x0F01 and last.input[1] == 0x10001, 'removeSpecialModel')
cp.loadSpecialCharacterForId(290, 'wmyst')
check(last.op == 0x0E9A and last.types == 'is' and last.input[1] == 290, 'loadSpecialCharacterForId: an id and a name')
cp.unloadSpecialCharacterFromId(290)
check(last.op == 0x0E9B and last.input[1] == 290, 'unloadSpecialCharacterFromId')

cp.getModelByName('infernus')
check(last.op == 0x0E9C and last.types == 's', 'getModelByName takes a string')

give = { 0x51234 }
check(cp.getTextureFromSprite(3) == 0x51234 and last.op == 0x0E3C, 'getTextureFromSprite: a slot in, a pointer out')
cp.addFxSystemParticle(5, 1, 2, 3, 0, 0, 1, 0.5, 1, 1, 1, 1, 1, 2)
check(last.op == 0x0EC0 and last.types == 'ifffffffffffff', 'addFxSystemParticle: a handle and 13 floats')
cp.setCharSecondPlayer(4, true, false)
check(last.op == 0x0EA0 and last.input[2] == 1 and last.input[3] == 0, 'setCharSecondPlayer: booleans as 1 and 0')

-- easing and noise run here, not through moonsamp_run
local plain = { ease = true, perlinNoise = true, perlinNoiseFractal = true, perlinNoiseFractal2d = true,
    perlinNoiseFractal3d = true, _bind = true }
local count, evcount = 0, 0
for name, f in pairs(cp) do
    if type(f) == 'function' and name:find('^setScriptEvent') then evcount = evcount + 1
    elseif type(f) == 'function' and not plain[name] and not name:find('^_') then count = count + 1 end
end
check(count == 167, ('a function per opcode in src/cleoplus.c (%d)'):format(count))
check(evcount == 10, ('ten script events (%d)'):format(evcount))

local ends = true
for mode = 0, 10 do
    for way = 0, 2 do
        if math.abs(cp.ease(0, mode, way)) > 1e-9 or math.abs(cp.ease(1, mode, way) - 1) > 1e-9 then ends = false end
    end
end
check(ends, 'every easing goes from 0 to 1')
check(math.abs(cp.ease(0.3, 4, 1) - 0.83193) < 1e-5, 'quintic out (CLEO+ overshot to 1.168)')
check(cp.ease(0.3, 99, 0) == 0.3, 'an unknown mode is linear')

-- CLEO+'s own SimplexNoise.cpp, built natively, gave these
local ref = {
    { 'n1', -3.7, 0.762325 },
    { 'n1', 0.5, 0.437432 },
    { 'n1', 123.456, 0.813059 },
    { 'n2', -3.7, -0.334579 },
    { 'n2', 0.5, -0.757499 },
    { 'n2', 123.456, -0.671865 },
    { 'n3', -3.7, 0.569561 },
    { 'n3', 0.5, 0.064485 },
    { 'n3', 123.456, -0.025478 },
    { 'f1', -3.7, -0.399909 },
    { 'f1', 0.5, 0.055617 },
    { 'f1', 123.456, 0.250197 },
    { 'f2', -3.7, -0.005972 },
    { 'f2', 0.5, 0.273502 },
    { 'f2', 123.456, 0.070927 },
    { 'f3', -3.7, -0.174349 },
    { 'f3', 0.5, 0.245881 },
    { 'f3', 123.456, 0.194280 },
}
local worst = 0
for _, r in ipairs(ref) do
    local k, x, v = r[1], r[2], r[3]
    local got
    if k == 'n1' then got = cp.perlinNoise(x)
    elseif k == 'n2' then got = cp.perlinNoiseFractal2d(x, x * 0.7 - 1.1, 1, 1, 1, 2, 0.5)
    elseif k == 'n3' then got = cp.perlinNoiseFractal3d(x, x * 0.7 - 1.1, 2.5 - x, 1, 1, 1, 2, 0.5)
    elseif k == 'f1' then got = cp.perlinNoiseFractal(x, 4, 1.5, 2, 2, 0.5)
    elseif k == 'f2' then got = cp.perlinNoiseFractal2d(x, x * 0.3, 3, 1.5, 2, 2, 0.5)
    else got = cp.perlinNoiseFractal3d(x, x * 0.3, -x, 5, 1.5, 2, 2, 0.5) end
    worst = math.max(worst, math.abs(got - v))
end
check(worst < 1e-4, ('noise matches CLEO+ (worst %.1e)'):format(worst))

-- script events: a fake queue behind moonsamp_events_want and moonsamp_events
do
    local queue, seq = {}, 100
    local function push(t, ...) seq = seq + 1; queue[seq] = { t, ... } end
    local want = ffi.cast('int (*)(int)', function(t)
        if t == 0x0EDA then return -1 end
        return seq + 1
    end)
    local drain = ffi.cast('int (*)(uint32_t *, int32_t *, int)', function(cur, out, max)
        local n = 0
        while cur[0] <= seq and n < max do
            local e = queue[cur[0]] or { 0 }
            for j = 0, 7 do out[n * 8 + j] = e[j + 1] or 0 end
            cur[0], n = cur[0] + 1, n + 1
        end
        return n
    end)
    cp._bindEvents(want, drain)
    local got = {}
    local function rec(name) return function(...) got[#got + 1] = { name, ... } end end
    local creates = rec('create')
    push(0x0ED3, 0x105, 7)                              -- before anyone asked: not delivered
    cp.setScriptEventCharCreate(true, creates)
    cp.setScriptEventCharDelete(true, rec('delete'))
    cp.setScriptEventCharDamage(true, rec('damage'))
    push(0x0ED3, 0x201, 105)
    push(0x0ED3, 0x302, 106); push(0x0ED2, 0x302, 106)  -- created and deleted within the frame
    push(0x0ED2, 0x105, 7)
    push(0x0EDE, 0x201, -0x7FFF0000, 24, 9, fbits(46.5))
    cp._pumpEvents()
    check(#got == 4 and got[1][1] == 'create' and got[1][2] == 0x201 and got[1][3] == 105,
          'a create reaches its callback with the handle and model')
    check(got[2] and got[2][1] == 'delete' and got[2][2] == 0x302 and got[3][1] == 'delete' and got[3][2] == 0x105,
          'a create deleted again in the same batch is left out; both deletes come')
    check(got[4] and got[4][1] == 'damage' and got[4][2] == 0x201 and got[4][3] == 0x80010000 and got[4][4] == 24
          and got[4][5] == 9 and got[4][6] == 46.5, 'char damage: char, entity pointer, weapon, body part, intensity')
    got = {}
    cp._pumpEvents()
    check(#got == 0, 'each event once')
    cp.setScriptEventCharCreate(false, creates)
    push(0x0ED3, 0x401, 1)
    cp._pumpEvents()
    check(#got == 0, 'toggle false takes the callback off')
    cp.setScriptEventCharCreate(true, function() error('boom') end)
    cp.setScriptEventCharCreate(true, creates)
    push(0x0ED3, 0x501, 2)
    cp._pumpEvents()
    check(#got == 1 and got[1][2] == 0x501, 'a callback that errors does not stop the next')
    got = {}
    cp.setScriptEventBulletImpact(true, rec('bullet'))
    push(0x0EE0, 0x101, -1, 3 + 1 * 256, 31, fbits(12.5), fbits(-3), fbits(40.25))
    cp._pumpEvents()
    local b = got[#got] or {}
    check(b[1] == 'bullet' and b[2] == 0x101 and b[3] == -1 and b[4] == 31 and b[5] == 12.5 and b[6] == -3
          and b[7] == 40.25 and b[8] == 3 and b[9] == 1, 'bullet impact: owner, victim, weapon, x, y, z, owner and victim types')
    check(not pcall(cp.setScriptEventCharCreate, true, 5), 'a callback must be a function')
    cp._bindEvents(nil)
    check(not pcall(cp.setScriptEventOnMenu, true, creates), 'an older moonsamp.asi: an error, not silence')
end

-- The SAMPFUNCS path: moonsamp off, the opcodes through the game's
-- interpreter (here a fake ProcessOneCommand that reads the code back).
do
    local core = require 'moonsamp'
    local seen, answer, answer_cond = nil, {}, 0
    local function process(thread, code)
        local s = ffi.cast('uint8_t *', code)
        seen = { name = ffi.string(thread + 8, 3), active = thread[0xC4],
                 ip = ffi.cast('uint32_t *', thread + 0x14)[0] == tonumber(ffi.cast('uintptr_t', code)) % 4294967296,
                 op = s[0] + s[1] * 256, bytes = {} }
        for k = 2, 40 do seen.bytes[#seen.bytes + 1] = s[k] end
        local locals = ffi.cast('int32_t *', thread + 0x3C)
        for k, v in ipairs(answer) do locals[k - 1] = v end
        thread[0xC5] = answer_cond
    end
    local function fresh(modules, version)
        core._bindInterpreter(process, modules, version)
        for _, name in ipairs({ 'cleoplus', 'newopcodes', 'cleo5' }) do package.loaded[name] = nil end
        return require 'cleoplus', require 'newopcodes', require 'cleo5'
    end
    local function starts(t, ...)
        for k, v in ipairs({ ... }) do if t[k] ~= v then return false end end
        return true
    end

    local cpc, noc, c5c = fresh({ ['CLEO.asi'] = true, ['CLEO+.cleo'] = true }, 0x04040000)
    check(cpc.available and core.runner == 'cleo', 'SAMPFUNCS path: cleoplus runs through CLEO when CLEO+.cleo is loaded')
    check(not noc.available and not c5c.available, 'SAMPFUNCS path: newopcodes needs NewOpcodes.cleo, cleo5 needs CLEO 5')
    local ok, err = pcall(noc.multiplyMatrices, 1, 2, 3)
    check(not ok and tostring(err):find('NewOpcodes.cleo', 1, true), 'a lib without its plugin errors and runs nothing: ' .. tostring(err))

    answer, answer_cond = { fbits(25) }, 0
    local pct = cpc.getCharHealthPercent(3)
    check(seen.op == 0x0E5C and starts(seen.bytes, 0x01, 3, 0, 0, 0, 0x03, 0, 0) and pct == 25,
          'getCharHealthPercent: 0E5C, an int, then a local for the float out')
    check(seen.name == 'lua' and seen.active == 1 and seen.ip, 'the stand-in script is active and its ip is the code')

    answer, answer_cond = { 0x0400 }, 1
    local got, trailer = cpc.getTrailerFromCar(-2)
    check(got == true and trailer == 0x0400 and starts(seen.bytes, 0x01, 0xFE, 0xFF, 0xFF, 0xFF), 'the condition comes from the script, a negative int as 4 bytes')

    answer, answer_cond = { 77 }, 1
    local loaded_ok, h = cpc.loadSpecialModel('ab', 'c')
    check(loaded_ok and h == 77 and seen.op == 0x0F00 and starts(seen.bytes, 0x0E, 2, 97, 98, 0x0E, 1, 99, 0x03, 0, 0),
          'strings go inline (0E, length, text)')

    answer = {}
    cpc.setCarAlarm(7, 2)
    check(starts(seen.bytes, 0x01, 7, 0, 0, 0, 0x01, 2, 0, 0, 0), 'two ints')

    cpc, noc, c5c = fresh({ ['CLEO.asi'] = true, ['NewOpcodes.cleo'] = true }, 0x05000000)
    check(not cpc.available and noc.available and c5c.available, 'NewOpcodes.cleo and CLEO 5 found, no CLEO+.cleo')
    check(not pcall(cpc.getCharHealthPercent, 3), 'cleoplus without CLEO+.cleo errors')
    check(not pcall(noc.getAudioStreamPositionTime, 5), 'audio streams need moonsamp: CLEO wants its own streams')
    check(not pcall(cpc.setScriptEventCharCreate, true, function() end), 'script events need moonsamp')

    answer = { fbits(1.5) }
    noc.rotateMatrixOnAxis(1, 0, 0, 1, 90, 0)
    check(seen.op == 0x0D01 and starts(seen.bytes, 0x01, 1, 0, 0, 0, 0x06), 'floats go as 06')

    core._bindInterpreter(nil)
    cpc = fresh(nil)
    check(not cpc.available and not pcall(cpc.getCharHealthPercent, 3), 'neither moonsamp nor CLEO: unavailable')
end

print(('\n%d passed, %d failed'):format(passed, failed))
os.exit(failed == 0 and 0 or 1)
