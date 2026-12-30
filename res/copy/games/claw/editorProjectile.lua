-- Directions are numbered like on a numeric keypad.
local up, down, left, right = 8, 2, 4, 6
local opposite = { [up] = down, [down] = up, [left] = right, [right] = left }
local variants = { [right] = 1, [left] = 2, [down] = 3, [up] = 4 }
local names = { [up] = "UP", [down] = "DOWN", [left] = "LEFT", [right] = "RIGHT" }

local function setDirection(obj, direction)
    obj.direction = direction
    obj.user1 = variants[direction]
end

-- Launchers of level 14 only shoot to the sides.
local function isLauncher(obj, ctx)
    local name = baseName(obj.imageSet)
    if name == "" then return ctx.level == 14 end
    return name:find("LAUNCH", 1, true) ~= nil
end

-- Graphics that don't come in versions for all directions stay.
local function hasDirections(imageSet)
    return imageSet == "" or baseName(imageSet):find("^SHOOTERS_") ~= nil
end

local function setImageSet(obj, launcher)
    if not hasDirections(obj.imageSet) then return end
    local name = launcher and (obj.direction == right and "LAUNCHLEFT" or "LAUNCHRIGHT") or
        "PUFFDART" .. (names[obj.direction] or "RIGHT")
    obj.imageSet = besides(obj.imageSet, "SHOOTERS_" .. name)
    obj.anim = obj.imageSet
end

-- The set that stands for the kind of the projectile in the list, whatever its direction is.
local function kindOf(obj, ctx)
    if not hasDirections(obj.imageSet) then return obj.imageSet end
    return besides(obj.imageSet, isLauncher(obj, ctx) and "SHOOTERS_LAUNCHLEFT" or "SHOOTERS_PUFFDARTRIGHT")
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
        if not opposite[obj.direction] then obj.direction = isLauncher(obj, ctx) and right or up end
        v.direction = obj.direction
        v.area = getMinMax(obj)
        v.imageSet = kindOf(obj, ctx)
        defaultZ(obj, 4010)
    end,
    layout = function(obj, v, ctx)
        local directions = {
            { value = left, icon = "Left" },
            { value = right, icon = "Right" },
        }
        if not isLauncher(obj, ctx) then
            table.insert(directions, 1, { value = up, icon = "Up" })
            table.insert(directions, { value = down, icon = "Down" })
        end
        local area = v.area
        return {
            imageSetField(ctx, availableWith(ctx, "projectiles", v.imageSet), 0),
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
            setImageSet(obj, isLauncher(obj, ctx))
        elseif field == "imageSet" then
            obj.imageSet = v.imageSet
            local launcher = isLauncher(obj, ctx)
            if launcher and isVertical(v.direction) then
                v.direction = right
                setDirection(obj, right)
            end
            setImageSet(obj, launcher)
        end
    end,
    save = function(obj, v)
        obj.speedX = isVertical(v.direction) and 0 or v.speed
        obj.speedY = isVertical(v.direction) and v.speed or 0
        obj.speed = v.delay
        obj.damage = v.damage
    end,
}
