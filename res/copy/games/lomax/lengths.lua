-- Numbers of objects that are lengths: ropes drawn as long as they are, and handles to drag on the map. Source: the code of the game.
local flags = include("flags")

local lengths = {}

local link, belowLast = 32, 17 -- the last link of a rope has a loose end below it

function lengths.sprite(obj, sprite)
    if obj.logic:sub(1, 4) ~= "Rope" then return sprite end
    local rope, looseEnd = 1, 2
    if obj.user1 > 0 then
        sprite.copies, sprite.stepY = obj.user1, link
        sprite.front = { { imageSet = sprite.imageSet, frame = looseEnd, y = (obj.user1 - 1) * link } }
    else
        sprite.frame, sprite.y = looseEnd, -link
    end
    return sprite
end

local function handle(number, x, y, stepX, stepY)
    return {
        field = "user" .. number, input = "parameter" .. number, x = x, y = y, stepX = stepX, stepY = stepY, min = 0, max = 100000
    }
end

local function rope(obj)
    local result = handle(1, obj.x, obj.y - link + belowLast, 0, link)
    result.min, result.max = 1, 1000
    return { result }
end

-- The range is the whole way, from one end to the other.
local function toAndFro(obj)
    local result = {}
    if obj.user3 ~= 0 then result[#result + 1] = handle(1, obj.x, obj.y, 0.5, 0) end
    if obj.user4 ~= 0 then result[#result + 1] = handle(2, obj.x, obj.y, 0, 0.5) end
    return result
end

local function mega(obj)
    local sinks = 4
    return flags.has(obj.smarts, sinks) and {} or toAndFro(obj)
end

local function wheel(obj) return { handle(1, obj.x, obj.y, 1, 0) } end
local function hanging(obj) return { handle(1, obj.x, obj.y, 0, -1) } end
local function standing(obj) return { handle(1, obj.x, obj.y, 0, 1) } end

local function skylift(obj)
    if obj.user1 == 0 then return {} end
    return { handle(3, obj.x, obj.y, obj.user1 < 0 and -1 or 1, obj.user2 / math.abs(obj.user1)) }
end

local handles = {
    Rope = rope, Mega = mega, Maja = toAndFro, Rota = wheel, Swin = hanging, Pinb = hanging, Flow = standing, Mind = standing,
    Skyl = skylift
}

function lengths.handles(obj)
    local get = handles[obj.logic:sub(1, 4)]
    return get and get(obj) or {}
end

return lengths
