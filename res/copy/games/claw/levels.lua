-- What differs between levels.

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
        pathElevators = { "LEVEL_ELEVATORS" },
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
        pathElevators = { "LEVEL_ELEVATOR1", "LEVEL_ELEVATOR2" },
    },
    [4] = {
        enemies = { rat, robberThief, cutThroat, { "Katherine", "LEVEL_KATHERINE" } },
        crumblingPeg = "LEVEL_CRUMBLINGBUSH",
        springboard = "LEVEL_SPRINGYFERN",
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
        pathElevators = { "LEVEL_GRILLELEVATOR" },
    },
    [7] = {
        enemies = {
            { "HermitCrab", "LEVEL_HERMITCRAB" }, { "HermitCrab", "LEVEL_BOMBERCRAB" }, seagull, redTailPirate,
            bearSailor
        },
        elevator = "LEVEL_AIRCART",
        crumblingPeg = "LEVEL_CRUMBLINPEG",
        springboard = "LEVEL_WATERROCK",
        pathElevators = { "LEVEL_AIRCART" },
    },
    [8] = {
        enemies = { punkRat, seagull, redTailPirate, bearSailor, { "Gabriel", "LEVEL_GABRIEL" } },
        togglePegs = { "LEVEL_PEG", "LEVEL_SINKBOEY", "LEVEL_CANNON2" },
        pathElevators = { "LEVEL_SINKPOT" },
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
        pathElevators = { "LEVEL_TRAPELEVATOR", "LEVEL_ELEVATOR1" },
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
    },
    [13] = {
        enemies = { chameleon, redTailPirate, bearSailor, { "RedTail", "LEVEL_REDTAIL" } },
        elevator = "LEVEL_ELEVATOR1",
        crumblingPeg = "LEVEL_CRUMBLINGBUSH",
        togglePegs = { "LEVEL_BOSSPEG" },
        springboard = "LEVEL_SPRINGYFERN",
        spikes = { "LEVEL_FLOORSPIKES1", "LEVEL_FLOORSPIKES2" },
        pathElevators = { "LEVEL_ELEVATOR1" },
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
    pathElevators = { "LEVEL_ELEVATOR" },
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

-- Levels with a boss end with a gem instead of a map piece.
function endsWithMapPiece(number)
    return number % 2 == 1 and number ~= 13
end

-- Turns the object into an enemy from the lists above. Some kinds share a logic and differ in a parameter.
function setEnemy(obj, enemy)
    obj.logic = enemy[1]
    obj.imageSet = enemy[2]
    obj.smarts = enemy[2] == "LEVEL_TIGERWHITE" and 1 or 0
    obj.user1 = enemy[2] == "LEVEL_BOMBERCRAB" and 1 or 0
end
