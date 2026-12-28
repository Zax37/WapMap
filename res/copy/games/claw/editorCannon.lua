-- Tower cannons are separate objects for each side, the skull cannon of level 9 is mirrored.
local atan2 = math.atan2 or math.atan -- newer versions of Lua have only the latter

local function truncate(number)
    return number < 0 and math.ceil(number) or math.floor(number)
end

-- Magnitude and angle of the speed. A positive x is always where the cannon points.
local function updatePolar(v)
    local x, y = v.speed[1], v.speed[2]
    v.linearSpeed = math.floor(math.sqrt(x * x + y * y))
    v.angle = math.floor(math.deg(atan2(y, x)) + 0.5) % 360
end

local function isSkull(ctx)
    return ctx.level == 9
end

return {
    title = "EditObj_WallCannon.WinCaption",
    open = function(obj, v, ctx)
        if isSkull(ctx) then
            v.right = not hasFlag(obj.drawFlags, flags.draw.mirror)
        else
            v.right = obj.imageSet ~= "LEVEL_TOWERCANNONLEFT"
            if v.right then obj.imageSet = "LEVEL_TOWERCANNONRIGHT" end
        end
        v.speed = { obj.speedX == 0 and 500 or obj.speedX, obj.speedY }
        v.speedX, v.speedY = v.speed[1], v.speed[2]
        updatePolar(v)
        defaultZ(obj, 3990)
    end,
    layout = function(obj, v)
        return {
            {
                kind = "choice", id = "right", label = "EditObj_WallCannon.Direction",
                options = {
                    { value = false, label = "EditObj_WallCannon.Left" },
                    { value = true, label = "EditObj_WallCannon.Right" },
                }
            },
            { kind = "vector", id = "speed", mirrored = not v.right },
            { kind = "number", id = "speedX", label = "EditObj_WallCannon.SpeedX" },
            { kind = "number", id = "speedY", label = "EditObj_WallCannon.SpeedY" },
            { kind = "number", id = "linearSpeed", label = "EditObj_WallCannon.LinSpeed", min = 0, max = maxInt },
            { kind = "number", id = "angle", label = "EditObj_WallCannon.Angle" },
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "right" then
            if isSkull(ctx) then
                local mirrored = hasFlag(obj.drawFlags, flags.draw.mirror)
                if mirrored == v.right then
                    obj.drawFlags = obj.drawFlags + (mirrored and -flags.draw.mirror or flags.draw.mirror)
                end
            else
                local logic = v.right and "TowerCannonRight" or "TowerCannonLeft"
                local imageSet = v.right and "LEVEL_TOWERCANNONRIGHT" or "LEVEL_TOWERCANNONLEFT"
                if obj.imageSet ~= imageSet then obj.x = obj.x + (v.right and 49 or -49) end -- stays in the same tower
                obj.logic, obj.imageSet = logic, imageSet
            end
        elseif field == "linearSpeed" or field == "angle" then
            v.angle = v.angle % 360
            local radians = math.rad(v.angle)
            v.speedX = truncate(v.linearSpeed * math.cos(radians))
            v.speedY = truncate(v.linearSpeed * math.sin(radians))
            v.speed = { v.speedX, v.speedY }
        else
            if field == "speed" then v.speedX, v.speedY = v.speed[1], v.speed[2] end
            v.speed = { v.speedX, v.speedY }
            updatePolar(v)
        end
    end,
    save = function(obj, v)
        obj.speedX, obj.speedY = v.speedX, v.speedY
    end,
}
