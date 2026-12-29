-- Kinds of objects, like in ../claw/types.lua.
local items = include("items")
local enemies = include("enemies")

local function chestOverlay(obj)
    for _, item in ipairs(items) do
        if item.id == obj.powerup and item.imageSet then
            return { { kind = "image", imageSet = item.imageSet, x1 = obj.x, y1 = obj.y } }
        end
    end
    return {}
end

local function spawnerOverlay(obj)
    local r, from, to = obj.userRect1, 32, 96
    local arrows = {}
    local function arrow(shown, x, y)
        if shown == 0 then return end
        arrows[#arrows + 1] = {
            kind = "arrow", x1 = obj.x + x * from, y1 = obj.y + y * from, x2 = obj.x + x * to, y2 = obj.y + y * to
        }
    end
    arrow(r.x1, -1, 0)
    arrow(r.y1, 0, -1)
    arrow(r.x2, 1, 0)
    arrow(r.y2, 0, 1)
    return arrows
end

local function teleporterOverlay(obj)
    if obj.speedX == 0 and obj.speedY == 0 or obj.speedX == obj.x and obj.speedY == obj.y then return {} end
    return { { kind = "arrow", x1 = obj.x, y1 = obj.y, x2 = obj.speedX, y2 = obj.speedY } }
end

local enemyLogics = {}
for i, enemy in ipairs(enemies) do enemyLogics[i] = enemy.logic end

return {
    { id = "item", logics = { "Powerup" }, editor = "item" },
    { id = "chest", logics = { "TreasureChest" }, editor = "chest", overlay = chestOverlay },
    { id = "enemy", logics = enemyLogics, editor = "enemy", traits = { "enemy" } },
    {
        id = "boss",
        logics = {
            "SpiderQueen", "MaulerBoss", "OgreBoss", "HagBoss", "SerpentBoss", "PhantomBoss", "TrollBoss", "DragonBoss"
        },
        traits = { "enemy", "boss" }
    },
    { id = "curse", logics = { "Curse" }, editor = "curse" },
    { id = "spawner", logics = { "Spawner" }, editor = "spawner", overlay = spawnerOverlay },
    { id = "door", logics = { "HorzDoor", "VertDoor" }, editor = "door" },
    { id = "doorTrigger", logics = { "DoorTrigger" }, editor = "doorTrigger" },
    { id = "teleporter", logics = { "Teleporter" }, editor = "teleporter", traits = { "warp" }, overlay = teleporterOverlay },
    { id = "exit", logics = { "EndOfLevel" }, traits = { "levelEnd" } },
}
