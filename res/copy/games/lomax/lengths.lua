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

local function free(x, y, shown, drag)
    local fields, inputs = {}, {}
    for i = 1, 4 do fields[i], inputs[i] = "user" .. i, "parameter" .. i end
    return { id = "way", x = x, y = y, fields = fields, inputs = inputs, shown = shown, drag = drag }
end

local function sign(n) return n < 0 and -1 or 1 end

-- The range is the whole way, from one end to the other. The handle is at the end where it goes first.
local function toAndFro(obj)
    if obj.user3 == 0 and obj.user4 == 0 then return {} end
    local function farthest(range, speed) return speed == 0 and 0 or range / 2 * sign(speed) end
    local straight = 6 -- closer than that to the middle of an axis it doesn't move along it
    -- An axis without a speed gets the one of the other axis, which makes the way a straight line.
    local function axis(distance, speed, other)
        if math.abs(distance) < straight then return 0, speed end
        return 2 * math.abs(distance), math.abs(speed ~= 0 and speed or other) * sign(distance)
    end
    return { free(obj.x + farthest(obj.user1, obj.user3), obj.y + farthest(obj.user2, obj.user4), { obj.user1, obj.user2 },
        function(o, x, y)
            local speedX, speedY = o.user3, o.user4
            o.user1, o.user3 = axis(x - o.x, speedX, speedY)
            o.user2, o.user4 = axis(y - o.y, speedY, speedX)
        end) }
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
    local steepest = 4 -- the range is counted across, so it can't go straight up
    return { free(obj.x + obj.user3 * sign(obj.user1), obj.y + obj.user3 * obj.user2 / math.abs(obj.user1), { obj.user3 },
        function(o, x, y)
            local speed = math.sqrt(o.user1 * o.user1 + o.user2 * o.user2)
            local side = x == o.x and sign(o.user1) or sign(x - o.x)
            local down = y - o.y
            local across = math.max(math.abs(x - o.x), math.ceil(math.abs(down) / steepest), 1)
            local whole = math.sqrt(across * across + down * down)
            o.user1 = side * math.max(1, math.floor(speed * across / whole + 0.5))
            o.user2 = math.floor(speed * down / whole + 0.5)
            o.user3 = across
        end) }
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
