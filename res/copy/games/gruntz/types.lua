-- Kinds of objects, like in ../claw/types.lua.
local looks = include("looks")
local path = include("path")
local tile, objectGuard = 32, 6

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
    if obj.points == objectGuard and (obj.minX > 0 or obj.maxX > 0) then
        drawing[#drawing + 1] = arrow(obj.x, obj.y, (obj.minX + 0.5) * tile, (obj.maxX + 0.5) * tile)
    end
    return drawing
end

local function teleporterOverlay(obj)
    if obj.speedX < 0 or obj.speedY < 0 then return {} end
    local x, y = (obj.speedX + 0.5) * tile, (obj.speedY + 0.5) * tile
    if math.abs(x - obj.x) < tile and math.abs(y - obj.y) < tile then return {} end
    return { arrow(obj.x, obj.y, x, y) }
end

local function middle(column, row) return (column + 0.5) * tile, (row + 0.5) * tile end

-- It starts at the object and goes round.
local function pathOverlay(obj)
    local places = { { middle(math.floor(obj.x / tile), math.floor(obj.y / tile)) } }
    for i, place in ipairs(path.read(obj)) do places[i + 1] = { middle(place[1], place[2]) } end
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

-- The edges of the area that slime goes round.
local function slimeOverlay(obj)
    if obj.speedX < 0 or obj.speedY < 0 then return {} end
    local x, y = middle(math.floor(obj.x / tile), math.floor(obj.y / tile))
    local toX, toY = middle(obj.speedX, obj.speedY)
    return {
        {
            kind = "area", x1 = math.min(x, toX), y1 = math.min(y, toY), x2 = math.max(x, toX), y2 = math.max(y, toY),
            fill = false
        }
    }
end

-- Only the links are drawn; the rectangles hold ids, not places.
local function nothing() return {} end

-- Opens a wormhole at one tile, which leads to another.
local function secretTeleporterOverlay(obj)
    local drawing, x, y = {}, middle(obj.score, obj.points)
    if obj.score >= 0 and obj.points >= 0 then
        drawing[1] = { kind = "image", imageSet = "GAME_WORMHOLE", x1 = x, y1 = y }
        drawing[2] = arrow(obj.x, obj.y, x, y)
    else
        x, y = obj.x, obj.y
    end
    if obj.speedX >= 0 and obj.speedY >= 0 then drawing[#drawing + 1] = arrow(x, y, middle(obj.speedX, obj.speedY)) end
    return drawing
end

return {
    { id = "grunt", logics = { "GruntStartingPoint" }, editor = "grunt", sprite = looks.grunt, overlay = gruntOverlay },
    { id = "pickup", logics = { "InGameIcon" }, editor = "pickup" },
    { id = "covered", logics = { "CoveredPowerup", "CoveredPowerUp" }, editor = "covered", sprite = looks.hiddenItem },
    { id = "giantRock", logics = { "GiantRock" }, editor = "giantRock", sprite = looks.hiddenItem },
    { id = "teleporter", logics = { "Teleporter" }, editor = "teleporter", overlay = teleporterOverlay },
    { id = "secretTeleporter", logics = { "SecretTeleporterTrigger" }, editor = "secretTeleporter",
        overlay = secretTeleporterOverlay },
    { id = "rollingBall", logics = { "RollingBall" }, editor = "rollingBall" },
    { id = "exit", logics = { "ExitTrigger" }, editor = "exit", traits = { "levelEnd" }, sprite = looks.exit },
    { id = "creationPoint", logics = { "GruntCreationPoint" }, editor = "creationPoint", sprite = looks.creationPoint },
    { id = "flag", logics = { "FortressFlag" }, editor = "flag", sprite = looks.flag },
    { id = "puddle", logics = { "GruntPuddle" }, editor = "puddle", sprite = looks.puddle },
    { id = "switch", logics = { "TileTriggerSwitch" }, editor = "switch", overlay = nothing },
    { id = "trigger", logics = { "TileTrigger" }, editor = "trigger", overlay = nothing },
    { id = "secretTrigger", logics = { "TileSecretTrigger" }, editor = "secretTrigger", overlay = nothing },
    { id = "checkpoint", logics = { "CheckpointTrigger" }, editor = "checkpoint", overlay = nothing },
    { id = "secretLevel", logics = { "SecretLevelTrigger" }, editor = "secretLevel" },
    { id = "voice", logics = { "VoiceTrigger" }, editor = "voice" },
    { id = "hazard", logics = { "StaticHazard" }, editor = "hazard" },
    { id = "ufo", logics = { "UFO" }, editor = "ufo", overlay = ufoOverlay },
    { id = "path", logics = { "RainCloud", "PathHazard" }, editor = "pathHazard", overlay = pathOverlay },
    { id = "slime", logics = { "KitchenSlime" }, editor = "slime", overlay = slimeOverlay },
    { id = "dropper", logics = { "ObjectDropper" }, editor = "dropper" },
    { id = "spotLight", logics = { "SpotLight" }, editor = "spotLight", overlay = lightOverlay },
    { id = "brick", logics = { "Brickz" }, editor = "brick", overlay = nothing },
    { id = "text", logics = { "InGameText" }, editor = "text" },
    { id = "guardPoint", logics = { "GuardPoint" }, editor = "guardPoint" },
    { id = "wayPoint", logics = { "WayPoint" }, editor = "wayPoint" },
    { id = "levelTime", logics = { "LevelTime" }, editor = "levelTime" },
    { id = "ambient", logics = { "GlobalAmbientSound" }, editor = "ambient" },
    { id = "toobSpikez", logics = { "ToobSpikez" }, editor = "toobSpikez" },
    {
        id = "decoration", editor = "decoration",
        logics = {
            "EyeCandy", "EyeCandyAni", "BehindCandy", "BehindCandyAni", "FrontCandy", "FrontCandyAni", "DoNothing"
        }
    },
}
