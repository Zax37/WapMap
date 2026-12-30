-- What the game puts in place of its markers, or adds to them: grunts, leaders on forts, hidden items and colors of teams.
-- Source: the code and maps of the game. An image that isn't loaded leaves the object as it is in the map.
local items = include("items")
local tile = 32

-- Images of grunts by the number of the tool.
local grunts = {
    [0] = "NORMAL", "BOMB", "BOOMERANG", "BRICK", "CLUB", "GAUNTLETZ", "GLOVEZ", "GOOBER", "GRAVITYBOOTZ", "GUNHAT",
    "NERFGUN", "ROCK", "SHIELD", "SHOVEL", "SPRING", "SPY", "SWORD", "TIMEBOMB", "TOOB", "WAND", "WARPSTONE", "WELDER",
    "WINGZ"
}
local firstToy, lastToy, scroll = 23, 32, 30

local function itemImage(id)
    for _, item in ipairs(items) do
        if item.id == id then return item.imageSet end
    end
end

-- Enemies of some behaviours always get the same tool.
local toolOfBehaviour = { [7] = 1, [8] = 3, [9] = 5, [10] = 7, [11] = 13, [12] = 17, [15] = 19 }
local scrollGrunt = 16

local colorOfBehaviour = {
    "GREEN", "DKGREEN", "YELLOW", "PURPLE", "PINK", "HOTPINK", "RED", "DKBLUE", "BLUE", "CYAN", "TURQ", "DKRED", "BLACK",
    "WHITE", "DKYELLOW", "DKYELLOW"
}

-- Players choose their colors before a battle, so these are only an example.
local colorOfTeam = { [0] = "ORANGE", "GREEN", "BLUE", "RED" }

local colorOfPuddle = {
    [0] = "ORANGE", "GREEN", "BLUE", "RED", "PURPLE", "YELLOW", "HOTPINK", "BLACK", "DKBLUE", "DKGREEN", "TURQ", "DKRED",
    "PINK", "DKYELLOW", "GREY", "CYAN", "WHITE"
}

local leaders = { [0] = "KING", "NAPOLEAN", "PATTON", "VIKING" }

-- How far the middle of the object's tile is, where the game puts what it makes from a marker.
local function toTile(obj)
    return math.floor(obj.x / tile) * tile + tile / 2 - obj.x, math.floor(obj.y / tile) * tile + tile / 2 - obj.y
end

local looks = {}

function looks.grunt(obj, ctx)
    local tool, toy, colors = obj.powerup, obj.damage, colorOfTeam[obj.smarts]
    if obj.smarts ~= 0 then
        tool = toolOfBehaviour[obj.points] or tool
        if obj.points == scrollGrunt then toy = scroll end
        colors = colorOfBehaviour[obj.points] or colors
    end
    local name = "GRUNTZ_" .. (grunts[tool] or grunts[0]) .. "GRUNT"
    local set
    for _, suffix in ipairs({ "_SOUTH_IDLE", "_SOUTH", "" }) do
        if not set and ctx.hasImageSet(name .. suffix) then set = name .. suffix end
    end
    if not set then return nil end
    local x, y = toTile(obj)
    local sprite = { imageSet = set, frame = 1, colors = colors, x = x, y = y }
    if toy >= firstToy and toy <= lastToy then
        sprite.front = { { imageSet = itemImage(toy), x = x, y = y - tile } }
    end
    return sprite
end

function looks.exit(obj)
    local leader = leaders[obj.smarts]
    if not leader then return nil end
    -- It mostly stands with its back to the player, but this image is easier to recognize.
    local x, y = toTile(obj)
    return {
        front = {
            { imageSet = "GRUNTZ_WARLORDZ_" .. leader .. "_IDLE", frame = 1, colors = colorOfTeam[obj.smarts], x = x, y = y }
        }
    }
end

function looks.flag(obj, ctx)
    local leader = leaders[obj.smarts]
    local set = leader and "GAME_FORTRESSFLAGZ_" .. leader
    if not set or not ctx.hasImageSet(set) then return nil end
    return { imageSet = set, colors = colorOfTeam[obj.smarts] }
end

function looks.creationPoint(obj) return { colors = colorOfTeam[obj.smarts] } end

function looks.puddle(obj, ctx)
    if not ctx.hasImageSet("GRUNTZ_GRUNTPUDDLE") then return nil end
    return { imageSet = "GRUNTZ_GRUNTPUDDLE", frame = 1, colors = colorOfPuddle[obj.score] }
end

local hiddenBomb = 99
function looks.hiddenItem(obj)
    local set = itemImage(obj.powerup)
    if obj.powerup == hiddenBomb then set = "GAME_TIMEBOMB"
    elseif obj.powerup == 0 and obj.points > 0 then set = "GAME_HELPBOX" end
    if not set then return nil end
    local x, y = toTile(obj)
    return { front = { { imageSet = set, x = x, y = y } } }
end

return looks
