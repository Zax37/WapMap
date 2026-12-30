-- Kinds of objects, like in ../claw/types.lua. Only those with a meaning of their own in the editor are listed; all others
-- come from the files of the map.
return function(assets)

local hints = include("hints")

local linkColor, reachColor = 0xFFFFC000, 0xFF60E0FF

local function sprite(obj, ctx) return assets.picture(obj.logic, ctx) end

local function potSprite(obj, ctx)
    local set = assets.imageSet("Krug")
    if ctx.hasImageSet(set) then return hints.pot(obj, ctx, { imageSet = set, frame = 1 }) end
    return hints.pot(obj, ctx, { imageSet = assets.markers, frame = assets.marker("pot") })
end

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

return {
    { id = "pot", logics = { "Pots" }, editor = "pot", sprite = potSprite, overlay = linkOverlay },
    { id = "waker", logics = { "Generator" }, editor = "waker", sprite = sprite, overlay = wakerOverlay },
    { id = "timer", logics = { "Timer" }, editor = "timer", sprite = sprite, overlay = linkOverlay },
    { id = "music", logics = { "Music" }, editor = "music", sprite = sprite, overlay = linkOverlay },
    { id = "start", logics = { "Start" }, editor = "object", sprite = sprite, overlay = linkOverlay },
    {
        id = "finish", logics = { "Finish" }, editor = "object", sprite = sprite, overlay = linkOverlay,
        traits = { "levelEnd" }
    },
    {
        id = "camera", logics = { "ScrollMap", "Scrollmap", "ForceScrolling", "Lock", "Zoom Colors" }, editor = "object",
        sprite = sprite, overlay = linkOverlay
    },
    { id = "object", anyLogic = true, editor = "object", sprite = sprite, overlay = linkOverlay },
}

end
