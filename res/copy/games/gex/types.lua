-- Kinds of objects, like in ../claw/types.lua. The value of an object says what it does and its type how it looks, so both
-- kinds here choose by the value.
return function(assets, objects)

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

return {
    {
        id = "object", anyLogic = true, editor = "object", sprite = sprite,
        traits = { "levelEnd" } -- only those that isEnd tells
    }
}

end
