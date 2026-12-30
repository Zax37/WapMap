-- Kinds of objects, like in ../claw/types.lua.
local looks = include("looks")
local tile = 32

local function arrow(x1, y1, x2, y2)
    return { kind = "arrow", x1 = x1, y1 = y1, x2 = x2, y2 = y2, color = 0xAAFFC000 }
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
    return { arrow(obj.x, obj.y, x, y) }
end

local rects = { "moveRect", "hitRect", "attackRect", "clipRect", "userRect1", "userRect2" }

local function middle(column, row) return (column + 0.5) * tile, (row + 0.5) * tile end

-- The way in tiles, two in each rectangle up to the first empty one. It starts at the object and goes round.
local function pathOverlay(obj)
    local places, ended = { { middle(math.floor(obj.x / tile), math.floor(obj.y / tile)) } }, false
    local function add(column, row)
        ended = ended or column == 0 and row == 0
        if not ended then places[#places + 1] = { middle(column, row) } end
    end
    for _, name in ipairs(rects) do
        local r = obj[name]
        add(r.x1, r.y1)
        add(r.x2, r.y2)
    end
    local drawing = {}
    for i, from in ipairs(places) do
        local to = places[i % #places + 1]
        if from[1] ~= to[1] or from[2] ~= to[2] then
            drawing[#drawing + 1] = arrow(from[1], from[2], to[1], to[2])
        end
    end
    return drawing
end

-- It carries two lights.
local function ufoOverlay(obj)
    local drawing = pathOverlay(obj)
    for side = -2, 2, 4 do
        drawing[#drawing + 1] = { kind = "image", imageSet = "LEVEL_SPOTLIGHT", x1 = obj.x + side * tile, y1 = obj.y }
    end
    return drawing
end

-- How far the light goes round the middle of its tile.
local function lightOverlay(obj)
    local x, y = middle(math.floor(obj.x / tile), math.floor(obj.y / tile))
    local radius = math.abs(obj.smarts) * tile
    if radius == 0 then radius = tile end
    return { { kind = "area", x1 = x - radius, y1 = y - radius, x2 = x + radius, y2 = y + radius, fill = false } }
end

-- Triggers list the switches that work them, up to the first zero.
local function eachSwitch(trigger, visit)
    for _, name in ipairs(rects) do
        local r = trigger[name]
        for _, side in ipairs({ "x1", "y1", "x2", "y2" }) do
            if r[side] == 0 then return end
            visit(r[side])
        end
    end
end

local triggers = { "TileTrigger", "TileSecretTrigger", "CheckpointTrigger" }

local function triggerOverlay(obj, ctx)
    local drawing = {}
    eachSwitch(obj, function(id)
        local switch = ctx.object(id)
        if switch then
            drawing[#drawing + 1] = arrow(switch.x, switch.y, obj.x, obj.y)
        end
    end)
    return drawing
end

local function switchOverlay(obj, ctx)
    local drawing = {}
    for _, logic in ipairs(triggers) do
        for _, trigger in ipairs(ctx.objects(logic, rects)) do
            eachSwitch(trigger, function(id)
                if id == obj.id then
                    drawing[#drawing + 1] = arrow(obj.x, obj.y, trigger.x, trigger.y)
                end
            end)
        end
    end
    return drawing
end

-- Opens a wormhole at one tile, which leads to another.
local function secretTeleporterOverlay(obj)
    local x, y = middle(obj.score, obj.points)
    local toX, toY = middle(obj.speedX, obj.speedY)
    return {
        { kind = "image", imageSet = "GAME_WORMHOLE", x1 = x, y1 = y },
        arrow(obj.x, obj.y, x, y),
        arrow(x, y, toX, toY),
    }
end

return {
    { id = "grunt", logics = { "GruntStartingPoint" }, editor = "grunt", sprite = looks.grunt, overlay = gruntOverlay },
    { id = "pickup", logics = { "InGameIcon" }, editor = "pickup" },
    { id = "covered", logics = { "CoveredPowerup", "CoveredPowerUp" }, editor = "covered", sprite = looks.hiddenItem },
    { id = "giantRock", logics = { "GiantRock" }, editor = "giantRock", sprite = looks.hiddenItem },
    { id = "teleporter", logics = { "Teleporter" }, editor = "teleporter", overlay = teleporterOverlay },
    { id = "secretTeleporter", logics = { "SecretTeleporterTrigger" }, overlay = secretTeleporterOverlay },
    { id = "rollingBall", logics = { "RollingBall" }, editor = "rollingBall" },
    { id = "exit", logics = { "ExitTrigger" }, editor = "exit", traits = { "levelEnd" }, sprite = looks.exit },
    { id = "creationPoint", logics = { "GruntCreationPoint" }, editor = "creationPoint", sprite = looks.creationPoint },
    { id = "flag", logics = { "FortressFlag" }, editor = "flag", sprite = looks.flag },
    { id = "puddle", logics = { "GruntPuddle" }, sprite = looks.puddle },
    { id = "trigger", logics = triggers, overlay = triggerOverlay },
    { id = "switch", logics = { "TileTriggerSwitch" }, overlay = switchOverlay },
    { id = "ufo", logics = { "UFO" }, overlay = ufoOverlay },
    { id = "path", logics = { "RainCloud", "PathHazard" }, overlay = pathOverlay },
    { id = "spotLight", logics = { "SpotLight" }, overlay = lightOverlay },
}
