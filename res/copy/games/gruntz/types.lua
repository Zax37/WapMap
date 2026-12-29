-- Kinds of objects, like in ../claw/types.lua.
local items = include("items")
local tile = 32

-- What's hidden, over the image that only shows in editors.
local function hiddenItem(obj)
    for _, item in ipairs(items) do
        if item.id == obj.powerup and item.imageSet then
            return { { kind = "image", imageSet = item.imageSet, x1 = obj.x, y1 = obj.y } }
        end
    end
    return {}
end

-- The area where an enemy wanders and, without the filling, the one it watches from its starting point.
local function gruntOverlay(obj)
    if obj.smarts == 0 then return {} end
    local drawing = {}
    local function area(left, top, right, bottom, fill)
        if left == 0 and top == 0 and right == 0 and bottom == 0 then return end
        drawing[#drawing + 1] = {
            kind = "area", x1 = obj.x - (left + 0.5) * tile, y1 = obj.y - (top + 0.5) * tile,
            x2 = obj.x + (right + 0.5) * tile, y2 = obj.y + (bottom + 0.5) * tile, fill = fill
        }
    end
    local r, range = obj.moveRect, obj.direction
    area(r.x1, r.y1, r.x2, r.y2, true)
    area(range, range, range, range, false)
    return drawing
end

local function teleporterOverlay(obj)
    if obj.speedX < 0 or obj.speedY < 0 then return {} end
    local x, y = (obj.speedX + 0.5) * tile, (obj.speedY + 0.5) * tile
    if math.abs(x - obj.x) < tile and math.abs(y - obj.y) < tile then return {} end
    return { { kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = x, y2 = y } }
end

return {
    { id = "grunt", logics = { "GruntStartingPoint" }, editor = "grunt", overlay = gruntOverlay },
    { id = "pickup", logics = { "InGameIcon" }, editor = "pickup" },
    { id = "covered", logics = { "CoveredPowerup", "CoveredPowerUp" }, editor = "covered", overlay = hiddenItem },
    { id = "giantRock", logics = { "GiantRock" }, editor = "giantRock", overlay = hiddenItem },
    { id = "teleporter", logics = { "Teleporter" }, editor = "teleporter", overlay = teleporterOverlay },
    { id = "rollingBall", logics = { "RollingBall" }, editor = "rollingBall" },
    { id = "exit", logics = { "ExitTrigger" }, editor = "exit", traits = { "levelEnd" } },
    { id = "creationPoint", logics = { "GruntCreationPoint" }, editor = "creationPoint" },
    { id = "flag", logics = { "FortressFlag" }, editor = "flag" },
}
