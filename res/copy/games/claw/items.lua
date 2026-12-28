-- Items that can be dropped or placed in containers, in the order of the item picker.
local items = {
    { id = 33, imageSet = "GAME_TREASURE_COINS" },
    { id = 1, imageSet = "GAME_TREASURE_GOLDBARS" },
    { id = 6, imageSet = "GAME_TREASURE_NECKLACE" },
    { id = 31, imageSet = "GAME_MAPPIECE" }, -- or a gem, see below
    { id = 2, imageSet = "GAME_TREASURE_RINGS_RED" },
    { id = 3, imageSet = "GAME_TREASURE_RINGS_GREEN" },
    { id = 4, imageSet = "GAME_TREASURE_RINGS_BLUE" },
    { id = 5, imageSet = "GAME_TREASURE_RINGS_PURPLE" },
    { id = 41, imageSet = "GAME_TREASURE_CHALICES_RED" },
    { id = 42, imageSet = "GAME_TREASURE_CHALICES_GREEN" },
    { id = 43, imageSet = "GAME_TREASURE_CHALICES_BLUE" },
    { id = 44, imageSet = "GAME_TREASURE_CHALICES_PURPLE" },
    { id = 7, imageSet = "GAME_TREASURE_CROSSES_RED" },
    { id = 8, imageSet = "GAME_TREASURE_CROSSES_GREEN" },
    { id = 9, imageSet = "GAME_TREASURE_CROSSES_BLUE" },
    { id = 10, imageSet = "GAME_TREASURE_CROSSES_PURPLE" },
    { id = 11, imageSet = "GAME_TREASURE_SCEPTERS_RED" },
    { id = 12, imageSet = "GAME_TREASURE_SCEPTERS_GREEN" },
    { id = 13, imageSet = "GAME_TREASURE_SCEPTERS_BLUE" },
    { id = 14, imageSet = "GAME_TREASURE_SCEPTERS_PURPLE" },
    { id = 15, imageSet = "GAME_TREASURE_GECKOS_RED" },
    { id = 16, imageSet = "GAME_TREASURE_GECKOS_GREEN" },
    { id = 17, imageSet = "GAME_TREASURE_GECKOS_BLUE" },
    { id = 18, imageSet = "GAME_TREASURE_GECKOS_PURPLE" },
    { id = 45, imageSet = "GAME_TREASURE_CROWNS_RED" },
    { id = 46, imageSet = "GAME_TREASURE_CROWNS_GREEN" },
    { id = 47, imageSet = "GAME_TREASURE_CROWNS_BLUE" },
    { id = 48, imageSet = "GAME_TREASURE_CROWNS_PURPLE" },
    { id = 49, imageSet = "GAME_TREASURE_JEWELEDSKULL_RED" },
    { id = 50, imageSet = "GAME_TREASURE_JEWELEDSKULL_GREEN" },
    { id = 51, imageSet = "GAME_TREASURE_JEWELEDSKULL_BLUE" },
    { id = 52, imageSet = "GAME_TREASURE_JEWELEDSKULL_PURPLE" },
    { id = 20, imageSet = "GAME_AMMO_SHOT" },
    { id = 21, imageSet = "GAME_AMMO_SHOTBAG" },
    { id = 19, imageSet = "GAME_AMMO_DEATHBAG" },
    { id = 22, imageSet = "GAME_CATNIPS_NIP1" },
    { id = 28, imageSet = "GAME_MAGIC_GLOW" },
    { id = 29, imageSet = "GAME_MAGIC_STARGLOW" },
    { id = 30, imageSet = "GAME_MAGICCLAW" },
    { id = 23, imageSet = "GAME_CATNIPS_NIP2" },
    { id = 24, imageSet = "LEVEL_HEALTH" },
    { id = 26, imageSet = "GAME_HEALTH_POTION1" },
    { id = 27, imageSet = "GAME_HEALTH_POTION2" },
    { id = 25, imageSet = "GAME_HEALTH_POTION3" },
    { id = 34, imageSet = "GAME_DYNAMITE" },
    { id = 53, imageSet = "GAME_POWERUPS_GHOST" },
    { id = 54, imageSet = "GAME_POWERUPS_INVULNERABLE" },
    { id = 55, imageSet = "GAME_POWERUPS_EXTRALIFE" },
    { id = 56, imageSet = "GAME_POWERUPS_FIRESWORD" },
    { id = 57, imageSet = "GAME_POWERUPS_LIGHTNINGSWORD" },
    { id = 58, imageSet = "GAME_POWERUPS_ICESWORD" },
    { id = 35, imageSet = "GAME_CURSES_AMMO" },
    { id = 36, imageSet = "GAME_CURSES_MAGIC" },
    { id = 37, imageSet = "GAME_CURSES_HEALTH" },
    { id = 38, imageSet = "GAME_CURSES_LIFE" },
    { id = 39, imageSet = "GAME_CURSES_TREASURE" },
    { id = 40, imageSet = "GAME_CURSES_FREEZE" },
    { id = 32, imageSet = "GAME_WARP", unusableHint = "EditObj_Inventory.E_32B" },
}

-- The health item of a level is saved under either of two numbers.
local aliases = { [61] = 24 }

local known = {}
for _, item in ipairs(items) do
    known[item.id] = true
    item.hint = "EditObj_Inventory.E_" .. item.id
end

-- The number the item is listed under, or nil if there is no such item.
function findItem(id)
    id = aliases[id] or id
    return known[id] and id
end

-- The image set of an item that is the same on every level.
function itemImageSet(id)
    for _, item in ipairs(items) do
        if item.id == id then return item.imageSet end
    end
end

-- A random item. The special ones are at the end of the list; a map piece or a gem is never drawn.
function randomItem(special)
    local index
    repeat index = math.random(1, special and #items - 1 or 32) until items[index].id ~= 31
    return items[index].id
end

return function(level)
    local result = {}
    for i, item in ipairs(items) do
        if item.id == 31 and not endsWithMapPiece(level) then
            item = { id = 31, imageSet = "LEVEL_GEM", hint = item.hint }
        end
        result[i] = item
    end
    return result
end
