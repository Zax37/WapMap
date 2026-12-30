-- Kinds of objects. The first one that matches an object's logic and image set is used.
--
-- Traits the editor knows: enemy, boss, treasure (can drop items), soundTrigger, checkpoint, levelEnd,
-- warp (leads to speedX, speedY), container (its contents can be randomized), noDescription (its parameters aren't
-- written on the map).

include("drawing")
include("drawingElevators")

local plankWidth = 64

-- Every item above the first one adds a crate to the stack.
local function crateStack(obj)
    local count = obj.powerup ~= 0 and 1 or 0
    for _, r in ipairs({ obj.userRect1, obj.userRect2 }) do
        for _, id in ipairs({ r.x1, r.y1, r.x2, r.y2 }) do
            if id ~= 0 then count = count + 1 end
        end
    end
    return { copies = count, stepY = -43 }
end

return {
    { id = "curse", logics = { "CursePowerup" }, editor = "curse" },
    {
        id = "pathElevator", logics = { "PathElevator" }, editor = "pathElevator", traits = { "noDescription" },
        overlay = function(obj) return drawElevatorPath(obj, readElevatorPath(obj)) end
    },
    {
        id = "checkpoint", logics = { "Checkpoint", "FirstSuperCheckpoint", "SecondSuperCheckpoint" },
        editor = "checkpoint", traits = { "checkpoint" }
    },
    { id = "checkpointPart", logicContains = "Checkpoint", traits = { "checkpoint" } },
    { id = "bossStager", logics = { "BossStager" }, editor = "checkpoint", traits = { "levelEnd" } },
    {
        id = "warp", logics = { "SpecialPowerup" }, imageSets = { "GAME_WARP", "GAME_VERTWARP" }, editor = "warp",
        traits = { "warp" }, overlay = warpOverlay
    },
    {
        id = "bossWarp", logics = { "BossWarp" }, imageSets = { "GAME_BOSSWARP" }, editor = "warp",
        traits = { "warp" }, overlay = warpOverlay
    },
    { id = "otherBossWarp", logics = { "BossWarp" }, traits = { "warp" } },
    { id = "cannon", logics = { "TowerCannonLeft", "TowerCannonRight", "SkullCannon" }, editor = "cannon" },
    { id = "crumblingPeg", logics = { "CrumblingPeg", "CrumblingPegNoRespawn" }, editor = "crumblingPeg" },
    {
        id = "statue", logics = { "FrontStatue", "BehindStatue" }, editor = "statue",
        traits = { "treasure", "container" }, contents = contents({ all = true, noWarps = true })
    },
    {
        id = "breakPlank", logics = { "BreakPlank" }, editor = "breakPlank",
        sprite = function(obj) return { copies = obj.width, stepX = plankWidth } end,
        handles = function(obj)
            return { { field = "width", x = obj.x - plankWidth / 2, y = obj.y, stepX = plankWidth, min = 1, max = 1000 } }
        end
    },
    {
        id = "crate", logics = { "FrontCrate", "BehindCrate" }, editor = "crate",
        traits = { "treasure", "container" }, contents = contents({ default = 33, noWarps = true })
    },
    {
        id = "crateStack", logics = { "FrontStackedCrates", "BackStackedCrates" }, editor = "crate",
        traits = { "treasure", "container" }, contents = contents({ all = true }), sprite = crateStack,
        overlay = contentsOverlay
    },
    { id = "treasure", logics = { "GlitterlessPowerup", "TreasurePowerup" }, editor = "treasure" },
    { id = "rope", logics = { "AniRope" }, editor = "rope" },
    { id = "stillRope", logics = { "DoNothing" }, imageSets = fromAnywhere("ROPE"), editor = "rope" },
    {
        id = "health", logics = { "HealthPowerup" }, exceptImageSets = { "GAME_CATNIPS_NIP1", "GAME_CATNIPS_NIP2" },
        editor = "health"
    },
    { id = "ammo", logics = { "AmmoPowerup", "MagicPowerup" }, editor = "health" },
    { id = "dynamite", logics = { "SpecialPowerup" }, imageSets = { "GAME_DYNAMITE" }, editor = "health" },
    {
        id = "levelEndPowerup", logics = { "SpecialPowerup" }, imageSets = { "GAME_MAPPIECE", "LEVEL_GEM" },
        editor = "powerup", traits = { "levelEnd" }
    },
    { id = "powerup", logics = { "SpecialPowerup", "HealthPowerup" }, editor = "powerup" },
    { id = "levelEnd", logics = { "EndOfLevelPowerup" }, traits = { "levelEnd" } },
    {
        id = "togglePeg", logics = { "TogglePeg", "TogglePeg2", "TogglePeg3", "TogglePeg4", "SlidingElevator" },
        editor = "togglePeg"
    },
    {
        id = "floorSpike",
        logics = {
            "FloorSpike", "FloorSpike2", "FloorSpike3", "FloorSpike4", "SawBlade", "SawBlade2", "SawBlade3",
            "SawBlade4"
        },
        editor = "floorSpike"
    },
    {
        id = "decoration",
        logics = {
            "FrontAniCandy", "BehindAniCandy", "FrontCandy", "BehindCandy", "DoNothing", "DoNothingNormal", "AniCycle",
            "AniCycleNormal", "SimpleAnimation"
        },
        editor = "decoration"
    },
    {
        id = "groundBlower", logics = { "GroundBlower" }, imageSets = fromAnywhere("BLOWING1"), editor = "springboard",
        sprite = function() return { frame = 4 } end, overlay = springboardOverlay
    },
    {
        id = "springboard", logics = { "SpringBoard", "GroundBlower", "WaterRock" }, editor = "springboard",
        overlay = springboardOverlay
    },
    {
        id = "soundTrigger", logicContains = "SoundTrigger", editor = "soundTrigger", traits = { "soundTrigger" },
        overlay = soundTriggerOverlay
    },
    { id = "projectile", logics = { "TProjectile" }, editor = "projectile" },
    {
        id = "elevator",
        logics = {
            "Elevator", "StartElevator", "TriggerElevator", "StopElevator", "OneWayStartElevator",
            "OneWayTriggerElevator", "StandardElevator"
        },
        editor = "elevator", overlay = elevatorOverlay
    },
    {
        id = "crabNest", logics = { "CrabNest" }, editor = "crabNest", traits = { "treasure" },
        contents = crabNestContents
    },
    {
        id = "shake", logics = { "Shake" }, editor = "shake",
        overlay = function(obj) return { areaOf(obj.attackRect) } end
    },
    { id = "laser", logics = { "Laser" }, editor = "laser" },
    {
        id = "stalactite", logics = { "Stalactite" }, editor = "stalactite",
        overlay = function(obj) return { areaOf(obj.userRect1) } end
    },
    { id = "lavaHand", logics = { "LavaHand" }, editor = "lavaHand" },
    { id = "ambient", logics = { "GlobalAmbientSound", "AmbientSound" }, editor = "ambient", overlay = ambientOverlay },
    {
        id = "spotAmbient", logics = { "SpotAmbientSound", "AmbientPosSound" }, editor = "ambient",
        overlay = spotAmbientOverlay
    },
    {
        id = "boss",
        logics = { "Raux", "Katherine", "Wolvington", "Gabriel", "Marrow", "Aquatis", "RedTail", "Omar" },
        editor = "enemy", traits = { "enemy", "boss", "treasure" }, contents = contents({ boss = true, all = true }),
        overlay = bossOverlay
    },
    {
        id = "tigerGuard", logics = { "TigerGuard" }, editor = "enemy", traits = { "enemy", "treasure" },
        contents = contents({ all = true }), overlay = contentsOverlay,
        sprite = function(obj) return obj.smarts == 1 and { imageSet = besides(obj.imageSet, "TIGERWHITE") } end
    },
    {
        id = "hermitCrab", logics = { "HermitCrab" }, editor = "enemy", traits = { "enemy", "treasure" },
        contents = contents({}), overlay = contentsOverlay,
        sprite = function(obj) return obj.user1 ~= 0 and { imageSet = besides(obj.imageSet, "BOMBERCRAB") } end
    },
    {
        id = "enemy",
        logics = {
            "Officer", "Soldier", "RobberThief", "CutThroat", "TownGuard1", "TownGuard2", "RedTailPirate",
            "BearSailor", "PegLeg", "CrazyHook", "Mercat", "Siren", "Chameleon", "Seagull"
        },
        editor = "enemy", traits = { "enemy", "treasure" }, contents = contents({ all = true }),
        overlay = contentsOverlay
    },
    {
        id = "punkRat", logics = { "PunkRat" }, editor = "enemy", traits = { "enemy" }, sprite = punkRat
    },
    { id = "smallEnemy", logics = { "Rat", "Fish" }, editor = "enemy", traits = { "enemy" } },
    { id = "text", logics = { "_WM_TEXT" }, editor = "text" },
    { id = "otherElevator", logicContains = "Elevator", overlay = elevatorOverlay },
}
