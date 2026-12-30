-- Tower cannons are separate objects for each side, the skull cannon is mirrored.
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

local function isSkull(obj)
    return obj.logic == "SkullCannon"
end

local function isLeftTower(imageSet)
    return baseName(imageSet) == "TOWERCANNONLEFT"
end

local function isTower(imageSet)
    return isLeftTower(imageSet) or baseName(imageSet) == "TOWERCANNONRIGHT"
end

-- A tower with graphics that have no other side keeps them.
local function setTower(obj, imageSet, right)
    obj.logic = right and "TowerCannonRight" or "TowerCannonLeft"
    obj.imageSet = isTower(imageSet) and besides(imageSet, right and "TOWERCANNONRIGHT" or "TOWERCANNONLEFT") or imageSet
end

local function setMirrored(obj, mirrored)
    local mirror = flags.draw.mirror
    if hasFlag(obj.drawFlags, mirror) ~= mirrored then obj.drawFlags = obj.drawFlags + (mirrored and mirror or -mirror) end
end

-- The set that stands for the kind of the cannon in the list, whichever side it's on.
local function kindOf(obj)
    return isLeftTower(obj.imageSet) and besides(obj.imageSet, "TOWERCANNONRIGHT") or obj.imageSet
end

return {
    title = "EditObj_WallCannon.WinCaption",
    open = function(obj, v, ctx)
        if isSkull(obj) then
            v.right = not hasFlag(obj.drawFlags, flags.draw.mirror)
        else
            v.right = obj.logic ~= "TowerCannonLeft"
            if isTower(obj.imageSet) then v.right = not isLeftTower(obj.imageSet) end
            if ctx.isNew and not isTower(obj.imageSet) then obj.imageSet = besides(obj.imageSet, "TOWERCANNONRIGHT") end
        end
        v.imageSet = kindOf(obj)
        v.speed = { obj.speedX == 0 and 500 or obj.speedX, obj.speedY }
        v.speedX, v.speedY = v.speed[1], v.speed[2]
        updatePolar(v)
        defaultZ(obj, 3990)
    end,
    layout = function(obj, v, ctx)
        return {
            imageSetField(ctx, availableWith(ctx, "cannons", kindOf(obj)), 0),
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
            if isSkull(obj) then
                setMirrored(obj, not v.right)
            else
                if (obj.logic == "TowerCannonLeft") == v.right then obj.x = obj.x + (v.right and 49 or -49) end -- stays in the same tower
                setTower(obj, obj.imageSet, v.right)
            end
        elseif field == "imageSet" then
            if logicOf("cannons", v.imageSet) == "SkullCannon" then
                obj.logic, obj.imageSet = "SkullCannon", v.imageSet
                setMirrored(obj, not v.right)
            else
                setTower(obj, v.imageSet, v.right)
                setMirrored(obj, false)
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
