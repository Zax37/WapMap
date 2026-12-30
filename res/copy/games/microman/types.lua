-- Kinds of objects, like in ../claw/types.lua.
return function(assets, kinds)

local pathColor, areaColor = 0xFFFFC000, 0xFF60E0FF
local ways = { [2] = { 0, 1 }, [4] = { -1, 0 }, [6] = { 1, 0 }, [8] = { 0, -1 } }

-- Directions are as on the numeric keypad. "nil" without one.
local function arrow(obj, direction, distance)
    local way = ways[direction]
    if not way or distance == 0 then return nil end
    return {
        kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = obj.x + way[1] * distance, y2 = obj.y + way[2] * distance,
        color = pathColor
    }
end

local function sprite(obj, ctx)
    local kind = kinds[obj.logic]
    if obj.imageSet == "" or not ctx.hasImageSet(obj.imageSet) then return { imageSet = assets.markers, frame = 1 } end
    return { imageSet = obj.imageSet, frame = kind and kind.frame or 1 }
end

local function overlay(obj)
    local fields, result = kinds[obj.logic].fields, {}
    if fields.elevator then
        result[1] = arrow(obj, obj.direction, obj.user1)
    elseif fields.range and obj.maxX > obj.minX then
        local half = math.max(math.floor(obj.height / 2), 1)
        result[1] = { kind = "area", x1 = obj.minX, y1 = obj.y - half, x2 = obj.maxX, y2 = obj.y + half, color = areaColor }
    elseif fields.target and obj.user1 ~= kinds.theEnd then
        result[1] = { kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = obj.user1, y2 = obj.user2, color = pathColor }
    elseif fields["return"] then
        result[1] = { kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = obj.x + obj.user1, y2 = obj.y + obj.user2, color = pathColor }
    elseif fields.stop then
        local across = obj.direction == 4 or obj.direction == 6
        result[1] = {
            kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = across and obj.user1 or obj.x, y2 = across and obj.y or obj.user1,
            color = pathColor
        }
    end
    if fields.heights then
        for _, y in ipairs({ obj.user1, obj.user2 }) do
            result[#result + 1] = { kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = obj.x, y2 = y, color = pathColor }
        end
    end
    return result
end

local isEnemy = {}
for _, name in ipairs(kinds.enemies) do isEnemy[name] = true end

local result = {}
for i, name in ipairs(kinds.names) do
    local boss = name == "RobotBoss" or name == "ShipBoss"
    result[i] = {
        id = name, logics = { name }, editor = isEnemy[name] and "enemy" or name, sprite = sprite, overlay = overlay,
        traits = isEnemy[name] and { "enemy", boss and "boss" or nil } or nil,
    }
end
for _, name in ipairs(kinds.elevators) do
    for _, entry in ipairs(result) do
        if entry.id == name then entry.editor = "elevator" end
    end
end
for _, entry in ipairs(result) do
    if kinds[entry.id].fields.target then
        entry.traits = { "levelEnd", "warp" }
        entry.destination = function(obj)
            if not kinds.isEnd(obj) then return { x = obj.user1, y = obj.user2 } end
        end
    end
end
-- An enemy that wasn't chosen yet.
result[#result + 1] = { id = "none", logics = { "" }, editor = "enemy", sprite = sprite }
return result

end
