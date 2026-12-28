-- Directions are numbered like on a numeric keypad.
local up, down, left, right = 8, 2, 4, 6
local opposite = { [up] = down, [down] = up, [left] = right, [right] = left }
local variants = { [right] = 1, [left] = 2, [down] = 3, [up] = 4 }
local names = { [up] = "UP", [down] = "DOWN", [left] = "LEFT", [right] = "RIGHT" }

local function setDirection(obj, direction)
    obj.direction = direction
    obj.user1 = variants[direction]
end

local function isVertical(direction)
    return direction == up or direction == down
end

return {
    title = "EditObj_Projectile.WinCaption",
    open = function(obj, v, ctx)
        local field = isVertical(obj.direction) and "speedY" or "speedX"
        if obj[field] < 0 then
            obj[field] = -obj[field]
            if opposite[obj.direction] then setDirection(obj, opposite[obj.direction]) end
        end
        v.speed = obj[field] == 0 and 100 or obj[field]
        v.delay = obj.speed == 0 and 500 or obj.speed
        v.damage = obj.damage == 0 and 5 or obj.damage
        if not opposite[obj.direction] then obj.direction = ctx.level == 14 and right or up end
        v.direction = obj.direction
        v.area = getMinMax(obj)
        defaultZ(obj, 4010)
    end,
    layout = function(obj, v, ctx)
        local directions = {
            { value = left, icon = "Left" },
            { value = right, icon = "Right" },
        }
        if ctx.level ~= 14 then
            table.insert(directions, 1, { value = up, icon = "Up" })
            table.insert(directions, { value = down, icon = "Down" })
        end
        local area = v.area
        return {
            {
                kind = "area", id = "area", label = "EditObj_Projectile.ActivationRect",
                invalid = isInvalidArea(area) or area[1] == area[3] or area[2] == area[4]
            },
            { kind = "choice", id = "direction", label = "EditObj_Projectile.Direction", options = directions },
            { kind = "number", id = "speed", label = "EditObj_Projectile.Speed", min = 1, max = maxInt },
            { kind = "number", id = "delay", label = "EditObj_Projectile.Delay", min = 1, max = maxInt },
            { kind = "number", id = "damage", label = "EditObj_Projectile.Damage", min = 1, max = maxInt },
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "area" then
            setMinMax(obj, v.area)
        elseif field == "direction" then
            setDirection(obj, v.direction)
            if ctx.level == 14 then
                obj.imageSet = v.direction == right and "LEVEL_SHOOTERS_LAUNCHLEFT" or "LEVEL_SHOOTERS_LAUNCHRIGHT"
            else
                obj.imageSet = "LEVEL_SHOOTERS_PUFFDART" .. names[v.direction]
            end
            obj.anim = obj.imageSet
        end
    end,
    save = function(obj, v)
        obj.speedX = isVertical(v.direction) and 0 or v.speed
        obj.speedY = isVertical(v.direction) and v.speed or 0
        obj.speed = v.delay
        obj.damage = v.damage
    end,
}
