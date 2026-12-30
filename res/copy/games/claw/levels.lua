-- What differs between levels, and which of it a map can use.

local rat = { "Rat", "LEVEL_RAT" }
local punkRat = { "PunkRat", "LEVEL_PUNKRAT" }
local seagull = { "Seagull", "LEVEL_SEAGULL" }
local officer = { "Officer", "LEVEL_OFFICER" }
local soldier = { "Soldier", "LEVEL_SOLDIER" }
local robberThief = { "RobberThief", "LEVEL_ROBBERTHIEF" }
local cutThroat = { "CutThroat", "LEVEL_CUTTHROAT" }
local townGuard1 = { "TownGuard1", "LEVEL_TOWNGUARD1" }
local townGuard2 = { "TownGuard2", "LEVEL_TOWNGUARD2" }
local redTailPirate = { "RedTailPirate", "LEVEL_REDTAILPIRATE" }
local bearSailor = { "BearSailor", "LEVEL_BEARSAILOR" }
local pegLeg = { "PegLeg", "LEVEL_PEGLEG" }
local crazyHook = { "CrazyHook", "LEVEL_CRAZYHOOK" }
local fish = { "Fish", "LEVEL_FISH" }
local mercat = { "Mercat", "LEVEL_MERCAT" }
local siren = { "Siren", "LEVEL_SIREN" }
local chameleon = { "Chameleon", "LEVEL_CHAMELEON" }

levels = {
    [1] = {
        enemies = { rat, officer, soldier },
        elevator = "LEVEL_ELEVATORS",
        crumblingPeg = "LEVEL_CRUMBLINGPEG",
        togglePegs = { "LEVEL_PEG" },
        elevators = { "LEVEL_ELEVATORS" },
    },
    [2] = {
        enemies = { punkRat, officer, soldier, { "Raux", "LEVEL_RAUX" } },
        togglePegs = { "LEVEL_PEGSLIDER" },
    },
    [3] = {
        enemies = { rat, robberThief, cutThroat },
        elevator = "LEVEL_ELEVATOR1",
        crumblingPeg = "LEVEL_CRUMBLINPEG1",
        crumblingPegs = { "LEVEL_CRUMBLINPEG2", "LEVEL_CRUMBLINPEG1" },
        spikes = { "LEVEL_FLOORSPIKES1", "LEVEL_FLOORSPIKES2" },
        elevators = { "LEVEL_ELEVATOR1", "LEVEL_ELEVATOR2" },
    },
    [4] = {
        enemies = { rat, robberThief, cutThroat, { "Katherine", "LEVEL_KATHERINE" } },
        crumblingPeg = "LEVEL_CRUMBLINGBUSH",
        springboard = "LEVEL_SPRINGYFERN",
        elevators = { "LEVEL_ELEVATOR", "LEVEL_STEPPINGSTONE" },
    },
    [5] = {
        enemies = { seagull, townGuard1, townGuard2 },
        togglePegs = { "LEVEL_SLIDAWAYPLANK" },
    },
    [6] = {
        enemies = { rat, seagull, townGuard1, townGuard2, { "Wolvington", "LEVEL_WOLVINGTON" } },
        elevator = "LEVEL_GRILLELEVATOR",
        crumblingPeg = "LEVEL_BREAKINGLEDGE",
        springboard = "LEVEL_BLOWING1",
        springboardLogic = "GroundBlower",
        elevators = { "LEVEL_GRILLELEVATOR", "LEVEL_WINDOWLEDGE" },
    },
    [7] = {
        enemies = {
            { "HermitCrab", "LEVEL_HERMITCRAB" }, { "HermitCrab", "LEVEL_BOMBERCRAB" }, seagull, redTailPirate,
            bearSailor
        },
        elevator = "LEVEL_AIRCART",
        crumblingPeg = "LEVEL_CRUMBLINPEG",
        springboard = "LEVEL_WATERROCK",
        elevators = { "LEVEL_AIRCART" },
    },
    [8] = {
        enemies = { punkRat, seagull, redTailPirate, bearSailor, { "Gabriel", "LEVEL_GABRIEL" } },
        togglePegs = { "LEVEL_PEG", "LEVEL_SINKBOEY", "LEVEL_CANNON2" },
        elevators = { "LEVEL_SINKPOT" },
    },
    [9] = {
        enemies = { seagull, pegLeg, crazyHook },
        springboard = "LEVEL_SPRINGBOX1",
        spikes = { "LEVEL_FLOORSAW" },
        saws = true, -- instead of spikes
        cannon = { "SkullCannon", "LEVEL_SKULLCANNON" },
    },
    [10] = {
        enemies = { seagull, pegLeg, crazyHook, { "Marrow", "LEVEL_MARROW" } },
        elevator = "LEVEL_TRAPELEVATOR",
        crumblingPeg = "LEVEL_CRUMBLEPEG",
        togglePegs = { "LEVEL_PEG" },
        spikes = { "LEVEL_FLOORSPIKES1" },
        elevators = { "LEVEL_TRAPELEVATOR", "LEVEL_ELEVATOR1" },
    },
    [11] = {
        enemies = { fish, mercat, siren },
        togglePegs = { "LEVEL_PEGSLIDER" },
        crate = "LEVEL_BREAKJEM",
    },
    [12] = {
        enemies = { fish, mercat, siren, { "Aquatis", "LEVEL_KINGAQUATIS" } },
        crumblingPeg = "LEVEL_CRUMBLINPEG",
        togglePegs = { "LEVEL_PEG" },
        springboard = "LEVEL_WATERROCK",
        elevators = { "LEVEL_ELEVATOR", "LEVEL_BOBROCK" },
    },
    [13] = {
        enemies = { chameleon, redTailPirate, bearSailor, { "RedTail", "LEVEL_REDTAIL" } },
        elevator = "LEVEL_ELEVATOR1",
        crumblingPeg = "LEVEL_CRUMBLINGBUSH",
        togglePegs = { "LEVEL_BOSSPEG" },
        springboard = "LEVEL_SPRINGYFERN",
        spikes = { "LEVEL_FLOORSPIKES1", "LEVEL_FLOORSPIKES2" },
        elevators = { "LEVEL_ELEVATOR1" },
    },
    [14] = {
        enemies = {
            chameleon, { "TigerGuard", "LEVEL_TIGER" }, { "TigerGuard", "LEVEL_TIGERWHITE" }, { "Omar", "LEVEL_OMAR" }
        },
        crumblingPeg = "LEVEL_CRUMBLINPEG2",
        togglePegs = { "LEVEL_SLIDERPEG" },
        crate = "LEVEL_STATUE",
        projectile = "LEVEL_SHOOTERS_LAUNCHLEFT",
    },
}

local defaults = {
    enemies = {},
    elevator = "LEVEL_ELEVATOR",
    elevators = { "LEVEL_ELEVATOR" },
    togglePegs = {},
    springboardLogic = "SpringBoard",
    spikes = { "LEVEL_FLOORSPIKES" },
    cannon = { "TowerCannonRight", "LEVEL_TOWERCANNONRIGHT" },
    crate = "LEVEL_CRATES",
    projectile = "LEVEL_SHOOTERS_PUFFDARTRIGHT",
}

-- Settings of a level, also of one that isn't in the table.
function levelInfo(number)
    local level = levels[number] or {}
    local result = {}
    for key, value in pairs(defaults) do result[key] = value end
    for key, value in pairs(level) do result[key] = value end
    return result
end

-- Files of the base level are called LEVEL_X (also the ones that a map adds to it), the map's own ones CUSTOM_X, and those
-- of other levels LEVEL5_X. In this order they are looked for.
local origins = { "LEVEL", "CUSTOM" }
for number = 1, #levels do origins[#origins + 1] = "LEVEL" .. number end

-- "LEVEL5_CRATES" gives "LEVEL5" and "CRATES". Others, like "GAME_WARP", give nothing.
function splitName(imageSet)
    local origin, name = imageSet:match("^(LEVEL%d*)_(.+)$")
    if origin then return origin, name end
    return imageSet:match("^(CUSTOM)_(.+)$")
end

-- The name without where it comes from, or an empty one.
function baseName(imageSet)
    local _, name = splitName(imageSet)
    return name or ""
end

-- Another image set from the same place as the given one.
function besides(imageSet, name)
    return (splitName(imageSet) or "LEVEL") .. "_" .. name
end

-- The image set of the base level and its namesakes from other places.
function fromAnywhere(name)
    local result = {}
    for i, origin in ipairs(origins) do result[i] = origin .. "_" .. name end
    return result
end

local function loadedSets(ctx)
    if not ctx.loadedSets then
        ctx.loadedSets = {}
        for _, name in ipairs(ctx.imageSets()) do ctx.loadedSets[name] = true end
    end
    return ctx.loadedSets
end

function isLoaded(ctx, imageSet) return loadedSets(ctx)[imageSet] == true end

-- A loaded image set with this name, or nil.
function findImageSet(ctx, name)
    for _, imageSet in ipairs(fromAnywhere(name)) do
        if loadedSets(ctx)[imageSet] then return imageSet end
    end
end

-- The same, but the one of the base level when there is none.
function imageSetOrDefault(ctx, name)
    return findImageSet(ctx, name) or "LEVEL_" .. name
end

-- LEVEL_STATUE is a crate on level 14 and a statue on level 5, which breaks and is filled in another way.
function isCrateStatue(imageSet, ctx)
    local origin, name = splitName(imageSet)
    return name == "STATUE" and (origin == "LEVEL14" or origin == "LEVEL" and ctx.level == 14)
end

-- What the levels have, without repetitions: lists of image sets and of pairs of a logic and an image set.
local known = {
    enemies = {}, crumblingPegs = {}, togglePegs = {}, elevators = { "LEVEL_ELEVATOR" }, springboards = {},
    spikes = { "LEVEL_FLOORSPIKES" }, crates = { "LEVEL_CRATES" }, projectiles = { "LEVEL_SHOOTERS_PUFFDARTRIGHT" },
    cannons = { { "TowerCannonRight", "LEVEL_TOWERCANNONRIGHT" } },
    -- One in a level, but a map can have those of more levels.
    ropes = { "LEVEL_ROPE" }, breakPlanks = { "LEVEL_BREAKPLANK" }, statues = { "LEVEL_STATUE" },
    crabNests = { "LEVEL_SANDHOLE" }, stalactites = { "LEVEL_PROJECTILES_STALACTITE" }, lasers = { "LEVEL_LASER" },
    lavaHands = { "LEVEL_LAVAHAND" }, food = { "LEVEL_HEALTH" },
}

local function setOf(entry) return type(entry) == "table" and entry[2] or entry end

local function addOnce(list, entry)
    if not entry then return end
    for _, other in ipairs(list) do
        if setOf(other) == setOf(entry) then return end
    end
    list[#list + 1] = entry
end

-- The lists of one level, also those that the table has as a single value.
local function listsOf(level)
    return {
        enemies = level.enemies, togglePegs = level.togglePegs, elevators = level.elevators,
        spikes = level.spikes, crumblingPegs = level.crumblingPegs or { level.crumblingPeg },
        springboards = { level.springboard and { level.springboardLogic or "SpringBoard", level.springboard } },
        crates = { level.crate }, projectiles = { level.projectile }, cannons = { level.cannon },
    }
end

for _, level in ipairs(levels) do
    for key, list in pairs(listsOf(level)) do
        for _, entry in ipairs(list or {}) do addOnce(known[key], entry) end
    end
end

-- Whether the list has the same thing under another name. Levels share many of their images, which only differ a little.
local function hasLookOf(ctx, list, imageSet)
    for i, entry in ipairs(list) do
        if baseName(setOf(entry)) == baseName(imageSet) and ctx.sameLook(setOf(entry), imageSet) then return i end
    end
end

-- Everything of one kind that can be used on the map: first what its base level has, then what else is known from other
-- levels and is among the graphics of the map. What looks the same is there once.
function available(ctx, kind)
    local result = {}
    for _, entry in ipairs(levels[ctx.level] and listsOf(levels[ctx.level])[kind] or {}) do addOnce(result, entry) end
    for _, origin in ipairs(origins) do
        for _, entry in ipairs(known[kind]) do
            local imageSet = origin .. "_" .. baseName(setOf(entry))
            local wrongStatue = baseName(imageSet) == "STATUE" and isCrateStatue(imageSet, ctx) ~= (kind == "crates")
            if loadedSets(ctx)[imageSet] and not wrongStatue and not hasLookOf(ctx, result, imageSet) then
                addOnce(result, type(entry) == "table" and { entry[1], imageSet } or imageSet)
            end
        end
    end
    -- Without the graphics of the game, or when the map has nothing of the kind.
    if not result[1] then
        for _, entry in ipairs(listsOf(defaults)[kind] or {}) do addOnce(result, entry) end
    end
    return result
end

-- Puts what the object has now in place of what looks the same, so that it is the chosen one and stays when it's chosen again.
-- Returns whether there was anything like that.
function useOwnLook(ctx, list, imageSet)
    for _, entry in ipairs(list) do
        if setOf(entry) == imageSet then return true end
    end
    local i = hasLookOf(ctx, list, imageSet)
    if i then list[i] = type(list[i]) == "table" and { list[i][1], imageSet } or imageSet end
    return i ~= nil
end

-- What an image set shared by many levels is told by, as text for a hint. Nothing for the graphics of the game.
function originText(ctx, imageSet)
    local origin = splitName(imageSet)
    if not origin then return end
    if origin == "CUSTOM" then return "{EditObj_Various.LookOfMap}" end
    local level = origin == "LEVEL" and ctx.level or tonumber(origin:match("%d+"))
    return string.format("{EditObj_Various.LookOfLevel} %d", level)
end

-- The same with what the object has now, if that is something else.
function availableWith(ctx, kind, imageSet)
    local result = {}
    for i, entry in ipairs(available(ctx, kind)) do result[i] = setOf(entry) end
    if imageSet ~= "" and not useOwnLook(ctx, result, imageSet) then result[#result + 1] = imageSet end
    return result
end

-- The logic that goes with the image set, for the kinds that have it in their lists.
function logicOf(kind, imageSet)
    for _, entry in ipairs(known[kind]) do
        if baseName(entry[2]) == baseName(imageSet) then return entry[1] end
    end
end

-- Whether the map has any graphics of this kind, whatever its base level is.
function hasAny(ctx, kind)
    for _, entry in ipairs(available(ctx, kind)) do
        if isLoaded(ctx, setOf(entry)) then return true end
    end
    return false
end

function isSaw(imageSet) return baseName(imageSet) == "FLOORSAW" end

-- Levels with a boss end with a gem instead of a map piece.
function endsWithMapPiece(number)
    return number % 2 == 1 and number ~= 13
end

-- Turns the object into an enemy from the lists above. Some kinds share a logic and differ in a parameter.
function setEnemy(obj, enemy)
    obj.logic = enemy[1]
    obj.imageSet = enemy[2]
    obj.smarts = baseName(enemy[2]) == "TIGERWHITE" and 1 or 0
    obj.user1 = baseName(enemy[2]) == "BOMBERCRAB" and 1 or 0
end
