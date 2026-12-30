-- Kinds of objects, like in ../claw/types.lua. Only those with a meaning of their own in the editor are listed; all others
-- come from the files of the map.
return function(assets)

local flags = include("flags")
local hints = include("hints")
local levels = include("levels")

local linkColor, reachColor = 0xFFFFC000, 0xFF60E0FF

-- How far to the front a depth is.
local order = { [0] = 3, 4, 8, 10, 12, 14, 6, 2 }

-- They have a picture, but the game shows them only later, or in other places.
local notThere = { Flas = true, Ufos = true, Ball = true, Boul = true, Buzz = true, Bubb = true, Smok = true, Zomb = true }

local function look(obj, picture)
    picture.order = order[flags.get(obj.smarts, flags.depth, 8)]
    picture.marker = picture.imageSet == assets.markers or notThere[obj.logic:sub(1, 4)]
        or flags.has(obj.smarts, flags.dormant)
    return picture
end

local lengths = include("lengths")
local function sprite(obj, ctx) return lengths.sprite(obj, look(obj, assets.picture(obj.logic, ctx))) end

local addPath = include("paths")(assets)
local surfaces = include("bridges")(assets)
local function bridgeSprite(obj, ctx)
    local result = sprite(obj, ctx)
    result.surfaces = surfaces(obj, ctx)
    -- The game shows only the board that leads to the other room, and not this picture of it.
    if result.surfaces and obj.logic == "Bret" then result.marker, result.alpha = true, 96 end
    return result
end

local function potSprite(obj, ctx)
    local set = assets.imageSet("Krug")
    local picture = ctx.hasImageSet(set) and { imageSet = set, frame = 1 }
        or { imageSet = assets.markers, frame = assets.marker("pot") }
    return hints.pot(obj, ctx, look(obj, picture))
end

-- Pictures of the background have a place on the screen, often repeated.
local higher = 16
local function farSprite(obj, ctx)
    local result = sprite(obj, ctx)
    if obj.user7 > 0 then result.alpha = math.min(obj.user7, 255) end
    result.y = obj.user8 - (flags.has(obj.smarts, 2) and higher or 0)
    result.onScreen = {
        paceX = obj.user4 / 100, paceY = obj.user6 / 100,
        everyX = math.max(obj.user1, 0), everyY = math.max(obj.user2, 0)
    }
    return result
end

local function toNextPart(obj, ctx)
    local place = levels.find(ctx.room.map, ctx.room.number)
    local room = place and levels.nextPart(place)
    if room then return { room = room, logic = "Start" } end
end

-- To the same place of the room this many steps further.
local function toBehind(obj, ctx, steps)
    local place = levels.find(ctx.room.map, ctx.room.number)
    local room = place and levels.behind(place, steps)
    if room then return { room = room, x = obj.x, y = obj.y } end
end

local function overPad(obj, ctx) return toBehind(obj, ctx, flags.has(obj.smarts, flags.special) and -1 or 1) end
local function overBridge(obj, ctx) return toBehind(obj, ctx, 1) end

-- The object that this one brings to life, or that belongs to it.
local function linkOverlay(obj, ctx)
    local other = obj.powerup ~= 0 and ctx.object(obj.powerup)
    if not other then return {} end
    return { { kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = other.x, y2 = other.y, color = linkColor } }
end

-- It works when the hero crosses this line.
local function wakerOverlay(obj, ctx)
    local result = linkOverlay(obj, ctx)
    local reach = obj.user1 ~= 0 and obj.user1 or assets.defaultReach
    result[#result + 1] = {
        kind = "area", x1 = obj.x - 1, y1 = obj.y - reach, x2 = obj.x + 1, y2 = obj.y, color = reachColor
    }
    return result
end

local function pathOverlay(obj, ctx)
    local result = addPath(obj, ctx)
    for _, command in ipairs(linkOverlay(obj, ctx)) do result[#result + 1] = command end
    return result
end

local function parallax()
    local result = { "Parallax" }
    for i = 2, 30 do result[i] = "Parallax " .. i end
    return result
end

return {
    { id = "pot", logics = { "Pots" }, editor = "pot", sprite = potSprite, overlay = linkOverlay },
    { id = "waker", logics = { "Generator" }, editor = "waker", sprite = sprite, overlay = wakerOverlay },
    {
        id = "finish", logics = { "Finish" }, editor = "object", sprite = sprite, overlay = linkOverlay,
        traits = { "levelEnd" }
    },
    {
        id = "exit", logics = { "Exit" }, editor = "object", sprite = sprite, overlay = linkOverlay,
        traits = { "levelEnd", "warp" }, destination = toNextPart
    },
    {
        id = "pad", logics = { "Superpad" }, editor = "object", sprite = sprite, overlay = linkOverlay,
        traits = { "warp" }, destination = overPad
    },
    {
        id = "bridge", logics = { "Bridge", "Bret", "Hangover" }, editor = "object", sprite = bridgeSprite, overlay = linkOverlay,
        traits = { "warp" }, destination = overBridge
    },
    { id = "far", logics = parallax(), editor = "object", sprite = farSprite, overlay = linkOverlay },
    {
        id = "object", anyLogic = true, editor = "object", sprite = sprite, handles = lengths.handles,
        overlay = pathOverlay
    },
}

end
