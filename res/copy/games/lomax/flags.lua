-- Bits of a number, without the operators that Lua 5.1 doesn't have.
local flags = {}

function flags.has(value, flag) return math.floor(value / flag) % 2 == 1 end

function flags.set(value, flag, on)
    if flags.has(value, flag) == (on or false) then return value end
    return on and value + flag or value - flag
end

-- A number kept in a few neighbouring bits: "flag" is the lowest one and "count" how many values it can have.
function flags.get(value, flag, count) return math.floor(value / flag) % count end
function flags.put(value, flag, count, number) return value + (number - flags.get(value, flag, count)) * flag end

flags.special = 1 -- what it means depends on the kind of the object
flags.zone = 256
flags.depth = 1024
flags.dormant = 8192
flags.fromStart = 16384
flags.linked = 32768 -- written by the editor together with the link

return flags
