--[[ The opcode runner for Lua: newopcodes.lua, cleo5.lua and cleoplus.lua
are built on it. MoonLoader cannot run an opcode it has no function for.
With moonsamp running, moonsamp_run writes the parameters in SCM format and
runs moonsamp's own handler, with or without CLEO. With SAMPFUNCS installed
moonsamp stays off, and the opcodes run through the game's interpreter
instead, reaching CLEO's handlers (CLEO+.cleo, NewOpcodes.cleo, CLEO 5).

Input letters: i an int, handle or pointer, b a boolean, f a float, s a
string, x a string or a number (a pointer to text, or an index), v an int
variable the opcode reads and writes. Letters that take no argument: o a
variable the opcode writes, e the end of a variable argument list. The
values of the v and o variables come back first, then the outputs after
them. Output letters: i an int, u an unsigned int (pointers), f a float, b a
boolean, s the text a char * points at. ]]
local ffi = require 'ffi'

pcall(ffi.cdef, 'int moonsamp_run(int op, const char *types, const int32_t *in, int nout, int32_t *out);')
pcall(ffi.cdef, 'int moonsamp_active(void);')
pcall(ffi.cdef, 'void *GetModuleHandleA(const char *name);')
pcall(ffi.cdef, 'uint32_t __stdcall CLEO_GetVersion(void);')

local M = {}
local run
local ins, outs = ffi.new('int32_t[48]'), ffi.new('int32_t[48]')
local bits = ffi.new('union { float f; int32_t i; }')
local charp = ffi.typeof('const char *')
local i32p = ffi.typeof('int32_t *')

-- Whether a module of that name is loaded.
local function loaded(name)
    local ok, h = pcall(function() return ffi.C.GetModuleHandleA(name) end)
    return ok and h ~= nil and tonumber(ffi.cast('uintptr_t', h)) ~= 0
end

-- The interpreter path: a stand-in CRunningScript (1.0 US) whose code is the
-- opcode and its parameters, run by CRunningScript::ProcessOneCommand.
local THREAD_SIZE, CODE_SIZE = 1024, 2048
local thread, code, process
local strings       -- the call's Lua strings, by parameter

local function interpret(op, types, input, nout, out)
    if not thread then
        thread, code = ffi.new('uint8_t[?]', THREAD_SIZE), ffi.new('uint8_t[?]', CODE_SIZE)
        process = process or ffi.cast('uint8_t (__thiscall *)(void *)', 0x469EB0)
    end
    ffi.fill(thread, THREAD_SIZE)
    local locals = ffi.cast(i32p, thread + 0x3C)
    local p, vars = 2, 0
    code[0], code[1] = op % 256, math.floor(op / 256) % 256
    types = ffi.string(types)
    for k = 1, #types do
        local t, v = types:sub(k, k), input[k - 1]
        if p > CODE_SIZE - 300 then return 0 end
        if t == 'e' then
            code[p] = 0
            p = p + 1
        elseif t == 'v' or t == 'o' then
            if vars >= 32 then return 0 end
            locals[vars] = t == 'v' and v or 0
            code[p], code[p + 1], code[p + 2] = 3, vars, 0
            p, vars = p + 3, vars + 1
        else
            local str = t == 's' and strings[k]
            local n = str and #str or 256
            if n < 256 then
                code[p], code[p + 1] = 0x0E, n
                ffi.copy(code + p + 2, str, n)
                p = p + 2 + n
            else
                code[p] = t == 'f' and 0x06 or 0x01
                ffi.cast(i32p, code + p + 1)[0] = v
                p = p + 5
            end
        end
    end
    if vars + nout > 32 then return 0 end
    for i = 0, nout - 1 do
        code[p], code[p + 1], code[p + 2] = 3, vars + i, 0
        p = p + 3
    end
    ffi.copy(thread + 8, 'lua', 3)
    local at = tonumber(ffi.cast('uintptr_t', code)) % 4294967296
    ffi.cast('uint32_t *', thread + 0x10)[0] = at
    ffi.cast('uint32_t *', thread + 0x14)[0] = at
    thread[0xC4] = 1
    if type(process) == 'function' then process(thread, code) else process(thread) end
    for i = 0, vars + nout - 1 do out[i] = locals[i] end
    return thread[0xC5]
end

local function moonsamp_on(lib)
    local ok, active = pcall(function() return lib.moonsamp_active end)
    if ok then return active() ~= 0 end
    return not loaded('SAMPFUNCS.asi')
end

do
    local ok, lib = pcall(ffi.load, 'moonsamp.asi')
    if ok then
        local has, fn = pcall(function() return lib.moonsamp_run end)
        if has and moonsamp_on(lib) then run, M.runner = fn, 'moonsamp' end
    end
    if not run and loaded('CLEO.asi') then run, M.runner = interpret, 'cleo' end
end
M.available = run ~= nil

local cleo_version
-- CLEO's version (0x05000000 for 5.0.0), 0 without CLEO.
function M.cleoVersion()
    if cleo_version then return cleo_version end
    cleo_version = 0
    if loaded('CLEO.asi') then
        local ok, lib = pcall(ffi.load, 'CLEO.asi')
        if ok then
            local got, v = pcall(function() return lib.CLEO_GetVersion() end)
            if got then cleo_version = tonumber(v) end
        end
    end
    return cleo_version
end

-- Whether a lib's opcodes can run: moonsamp has them all; through CLEO,
-- need names the plugin module that has them, or is the CLEO version.
function M.provides(need)
    if M.runner == 'moonsamp' then return true end
    if M.runner ~= 'cleo' then return false end
    if type(need) == 'number' then return M.cleoVersion() >= need end
    return loaded(need)
end

-- For tests: a C function (or ffi callback) with moonsamp_run's signature.
function M._bind(fn)
    run = fn
    M.available = fn ~= nil
    M.runner = fn and 'moonsamp' or nil
end

-- For tests: the interpreter path, with fn(thread, code) in place of
-- ProcessOneCommand, the loaded modules as a set and CLEO's version.
function M._bindInterpreter(fn, modules, version)
    process, thread = fn, nil
    run = fn and interpret or nil
    M.available = fn ~= nil
    M.runner = fn and 'cleo' or nil
    cleo_version = version
    loaded = function(name) return modules ~= nil and modules[name] == true end
end

-- A lib's call function: errors with lib.needs when lib is not available.
function M.caller(lib)
    return function(op, inputs, outputs, cond, ...)
        if not lib.available then error(lib.needs, 2) end
        return M.call(op, inputs, outputs, cond, ...)
    end
end

local function i32(v)
    if v == nil or v == false then return 0 end
    if v == true then return 1 end
    if type(v) == 'cdata' then v = tonumber(ffi.cast('uintptr_t', v)) end
    v = math.floor(v) % 4294967296
    return v >= 2147483648 and v - 4294967296 or v
end
M.i32 = i32

local function decode(t, raw)
    raw = tonumber(raw)
    if t == 'f' then
        bits.i = raw
        return tonumber(bits.f)
    elseif t == 'u' then
        return raw % 4294967296
    elseif t == 'b' then
        return raw ~= 0
    elseif t == 's' then
        return raw ~= 0 and ffi.string(ffi.cast(charp, raw % 4294967296)) or nil
    end
    return raw
end

-- Runs op: inputs as above, outputs one letter per value it returns.
-- Strings stay in `keep` until the call is over.
function M.call(op, inputs, outputs, cond, ...)
    if not run then error('needs moonsamp.asi, or CLEO with SAMPFUNCS', 3) end
    local args, sig, keep, a, vars = { ... }, {}, {}, 0, 0
    for k = 1, #inputs do
        local t = inputs:sub(k, k)
        if t == 'o' or t == 'e' then
            ins[k - 1] = 0
            if t == 'o' then vars = vars + 1 end
            sig[k] = t
        else
            a = a + 1
            local v = args[a]
            if t == 'f' then
                bits.f = v or 0
                ins[k - 1] = bits.i
                sig[k] = 'f'
            elseif t == 's' or (t == 'x' and type(v) == 'string') then
                keep[k] = tostring(v or '')
                ins[k - 1] = i32(ffi.cast('uintptr_t', ffi.cast(charp, keep[k])))
                sig[k] = 's'
            else
                ins[k - 1] = i32(v)
                if t == 'v' then vars = vars + 1 end
                sig[k] = t == 'v' and 'v' or 'i'
            end
        end
    end
    strings = keep
    local result = run(op, table.concat(sig), ins, #outputs - vars, outs) ~= 0
    strings = nil
    local r = {}
    for k = 1, #outputs do r[k] = decode(outputs:sub(k, k), outs[k - 1]) end
    if cond then return result, unpack(r, 1, #outputs) end
    return unpack(r, 1, #outputs)
end

-- MoonLoader's AudioStream object keeps its BASS channel at +8 (0.26:
-- 0x1012BE60, 027: 0x1012A050); the userdata reaches it differently in each
-- build. 026's path is tried first, then the userdata's first words as the
-- object or a pointer to it; a channel counts when BASS knows the handle.
-- Anything that is not a userdata is taken as a channel already.
local u32p = ffi.typeof('uint32_t *')
pcall(ffi.cdef, [[
int BASS_ChannelIsActive(uint32_t handle);
int BASS_ErrorGetCode(void);
int IsBadReadPtr(const void *p, uintptr_t n);
]])
local bass
do
    local ok, lib = pcall(ffi.load, 'bass.dll')
    if ok then bass = lib end
end

local function read(at)
    if not at or at == 0 or ffi.C.IsBadReadPtr(ffi.cast('void *', at), 4) ~= 0 then return nil end
    return tonumber(ffi.cast(u32p, at)[0])
end

local function is_channel(c)
    if not c or c == 0 or not bass then return false end
    bass.BASS_ChannelIsActive(c)
    return bass.BASS_ErrorGetCode() == 0
end

local function from_object(obj) return obj and read(obj + 8) end

local function candidates(a)
    local c = a + 4 + (-a) % 4
    local d = c + (-c) % 4
    local list = { function() local p = read(d + (-(d + 4)) % 4 + 4); return from_object(read(p)) end }
    for k = 0, 7 do
        list[#list + 1] = function() return from_object(a + 4 * k) end
        list[#list + 1] = function() return from_object(read(a + 4 * k)) end
        list[#list + 1] = function() return from_object(read(read(a + 4 * k))) end
    end
    return list
end

local stream_layout     -- the candidate that worked last, tried first
function M.channel(stream)
    if type(stream) ~= 'userdata' then return stream end
    local list = candidates(tonumber(ffi.cast('uintptr_t', ffi.cast('void *', stream))))
    if stream_layout then
        local c = list[stream_layout]()
        if is_channel(c) then return c end
    end
    for k, f in ipairs(list) do
        local c = f()
        if is_channel(c) then
            stream_layout = k
            return c
        end
    end
    return 0
end

-- target[name] runs op on an audio stream, its first argument. Only
-- moonsamp takes BASS channels: CLEO's handlers want CLEO's own streams.
function M.define_audio(target, name, op, inputs, outputs, cond)
    target[name] = function(stream, ...)
        if not target.available then error(target.needs, 2) end
        if M.runner ~= 'moonsamp' then error(name .. ' needs moonsamp.asi: CLEO takes only its own streams', 2) end
        return M.call(op, inputs, outputs, cond, M.channel(stream), ...)
    end
end

-- target[name] runs op.
function M.define(target, name, op, inputs, outputs, cond)
    target[name] = function(...)
        if not target.available then error(target.needs, 2) end
        return M.call(op, inputs, outputs, cond, ...)
    end
end
return M
