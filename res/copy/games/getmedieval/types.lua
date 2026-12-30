-- Kinds of objects, like in ../claw/types.lua.
local items = include("items")
local enemies = include("enemies")

local function arrow(x1, y1, x2, y2)
    return { kind = "arrow", x1 = x1, y1 = y1, x2 = x2, y2 = y2, color = 0xAAFFC000 }
end

-- What's inside is always shown: an item, or the thief or curse that comes out.
local function released(obj)
    for _, item in ipairs(items) do
        if item.id and item.id == obj.powerup and item.imageSet then return item.imageSet end
    end
    return obj.powerup == 50 and "ENEMIES_ROBBERTHIEF_SOUTH_WALK" or nil
end

local function chestSprite(obj)
    local set = released(obj)
    return set and { front = { { imageSet = set } } } or nil
end

-- Spawners only let out a thief or a curse, when they are destroyed.
local function spawnerSprite(obj)
    return (obj.powerup == 50 or obj.powerup >= 100) and chestSprite(obj) or nil
end

local function curseSprite(obj)
    return { front = { { imageSet = "GAME_CURSEICONS_CURSE" .. obj.powerup, y = -40 } } }
end

-- What opens the door. The rest are not locked, or only open with a trigger.
local keys = { "GAME_POWERUPS_KEY1", "GAME_POWERUPS_KEY2", "GAME_POWERUPS_KEY3", "GAME_POWERUPS_ARTIFACT1" }
local function doorSprite(obj)
    local set = keys[obj.smarts]
    return set and { front = { { imageSet = set, y = -28 } } } or nil
end

local function doorArrow(obj, ctx, id)
    local door = id ~= 0 and ctx.object(id)
    if not door or door.logic ~= "HorzDoor" and door.logic ~= "VertDoor" then return {} end
    return { arrow(obj.x, obj.y, door.x, door.y) }
end
local function doorTriggerOverlay(obj, ctx) return doorArrow(obj, ctx, obj.smarts) end
local function bossOverlay(obj, ctx) return doorArrow(obj, ctx, obj.powerup) end -- opened when the boss dies

-- What opens this door.
local bosses = {
    "SpiderQueen", "MaulerBoss", "OgreBoss", "HagBoss", "SerpentBoss", "PhantomBoss", "TrollBoss", "DragonBoss"
}
local function doorOverlay(obj, ctx)
    local drawing = {}
    local function find(logic, field)
        for _, other in ipairs(ctx.objects(logic, { field })) do
            if other[field] == obj.id then
                drawing[#drawing + 1] = arrow(other.x, other.y, obj.x, obj.y)
            end
        end
    end
    find("DoorTrigger", "smarts")
    for _, boss in ipairs(bosses) do find(boss, "powerup") end
    return drawing
end

-- Where the enemies come out, and which ones.
local function spawnerOverlay(obj, ctx)
    local r, from, to, beyond = obj.userRect1, 32, 96, 128
    local drawing = {}
    local function add(shown, x, y, direction)
        if shown == 0 then return end
        drawing[#drawing + 1] = arrow(obj.x + x * from, obj.y + y * from, obj.x + x * to, obj.y + y * to)
        local set = "ENEMIES_" .. obj.name:upper() .. "_" .. direction .. "_WALK"
        if ctx.hasImageSet(set) then
            drawing[#drawing + 1] = { kind = "image", imageSet = set, x1 = obj.x + x * beyond, y1 = obj.y + y * beyond }
        end
    end
    add(r.x1, -1, 0, "WEST")
    add(r.y1, 0, -1, "NORTH")
    add(r.x2, 1, 0, "EAST")
    add(r.y2, 0, 1, "SOUTH")
    return drawing
end

-- Where the voice is heard: half of the width and height, by the beginning of the logic.
local voiceSizes = {
    { "Big", 128, 128 }, { "Small", 32, 32 }, { "Huge", 256, 256 }, { "Tiny", 16, 16 }, { "Tall", 32, 100 }, { "Wide", 100, 32 }
}
local function voiceOverlay(obj)
    local width, height = 64, 64
    for _, size in ipairs(voiceSizes) do
        if obj.logic:sub(1, #size[1]) == size[1] then width, height = size[2], size[3] end
    end
    return { { kind = "area", x1 = obj.x - width, y1 = obj.y - height, x2 = obj.x + width, y2 = obj.y + height } }
end

local function teleporterOverlay(obj)
    if obj.speedX == 0 and obj.speedY == 0 or obj.speedX == obj.x and obj.speedY == obj.y then return {} end
    return { arrow(obj.x, obj.y, obj.speedX, obj.speedY) }
end

local enemyLogics = {}
for i, enemy in ipairs(enemies) do enemyLogics[i] = enemy.logic end

return {
    { id = "item", logics = { "Powerup" }, editor = "item" },
    { id = "chest", logics = { "TreasureChest" }, editor = "chest", sprite = chestSprite },
    { id = "enemy", logics = enemyLogics, editor = "enemy", traits = { "enemy" } },
    { id = "boss", logics = bosses, traits = { "enemy", "boss" }, overlay = bossOverlay },
    { id = "curse", logics = { "Curse" }, editor = "curse", sprite = curseSprite },
    { id = "spawner", logics = { "Spawner" }, editor = "spawner", sprite = spawnerSprite, overlay = spawnerOverlay },
    { id = "door", logics = { "HorzDoor", "VertDoor" }, editor = "door", sprite = doorSprite, overlay = doorOverlay },
    { id = "doorTrigger", logics = { "DoorTrigger" }, editor = "doorTrigger", overlay = doorTriggerOverlay },
    { id = "teleporter", logics = { "Teleporter" }, editor = "teleporter", traits = { "warp" }, overlay = teleporterOverlay },
    { id = "bossWarp", logics = { "BossWarp" }, overlay = teleporterOverlay },
    { id = "exit", logics = { "EndOfLevel" }, traits = { "levelEnd" } },
    { id = "voice", logicContains = "VoiceTrigger", overlay = voiceOverlay },
}
