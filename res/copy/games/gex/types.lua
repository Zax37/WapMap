-- Kinds of objects, like in ../claw/types.lua. The value of an object says what it does and its type how it looks, so both
-- kinds here choose by the value.
return function(assets, objects)

local linkColor = 0xFFFFC000

local function sprite(obj, ctx)
    local known = objects.known[objects.valueOf(obj)]
    if known and known.power and ctx.hasImageSet(assets.powers) then
        return { imageSet = assets.powers, frame = known.power.frame + 1 }
    end
    local positions = assets.positions[obj.logic]
    if positions and ctx.hasImageSet(assets.imageSet(obj.logic)) then
        local group = known and known.group
        if not group or not positions[group] then group = assets.first[obj.logic] end
        return { imageSet = assets.imageSet(obj.logic), frame = group + 1 }
    end
    return assets.marker(known and known.marker or "object")
end

-- Objects that come together with this one.
local function overlay(obj, ctx)
    local result = {}
    for i = 1, 8 do
        local other = obj["user" .. i] ~= 0 and ctx.object(obj["user" .. i])
        if other then
            result[#result + 1] = { kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = other.x, y2 = other.y, color = linkColor }
        end
    end
    return result
end

return {
    {
        id = "object", anyLogic = true, editor = "object", sprite = sprite, overlay = overlay,
        traits = { "levelEnd" } -- only those that isEnd tells
    }
}

end
