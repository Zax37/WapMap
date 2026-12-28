-- Kinds of objects. The first one that matches an object's logic and image set is used.
--
-- Traits the editor knows: enemy, boss, treasure (can drop items), soundTrigger, checkpoint, levelEnd,
-- warp (leads to speedX, speedY), container (its contents can be randomized).

local function rectIsEmpty(r)
    return r.x1 == 0 or r.y1 == 0 or r.x2 == 0 or r.y2 == 0
end

local function areaOf(r, options)
    if r.x1 == r.x2 and r.y1 == r.y2 then return nil end
    local area = { kind = "area", x1 = r.x1, y1 = r.y1, x2 = r.x2, y2 = r.y2 }
    for key, value in pairs(options or {}) do area[key] = value end
    return area
end

-- Items an object drops. "all" reads further than the powerup field, up to the first gap if stopAtGap is set.
local function contents(options)
    return function(obj)
        local result = {}
        local function add(id)
            id = findItem(id)
            if not id then return false end
            result[#result + 1] = id
            return true
        end
        if options.boss then add(31) end
        if obj.powerup == 0 and options.default then
            add(options.default)
        else
            add(obj.powerup)
            if options.needsPowerup and obj.powerup == 0 then return result end
        end
        if options.all then
            for _, r in ipairs({ obj.userRect1, obj.userRect2 }) do
                for _, id in ipairs({ r.x1, r.y1, r.x2, r.y2 }) do
                    if not add(id) and options.stopAtGap then return result end
                end
            end
        end
        return result
    end
end

local function warpOverlay(obj)
    return {
        { kind = "image", imageSet = "CLAW", frame = 401, x1 = obj.speedX, y1 = obj.speedY, color = 0xBBFFFFFF },
        { kind = "text", text = "EditObj_Warp.SpawnPos", values = { obj.speedX, obj.speedY }, x1 = obj.speedX, y1 = obj.speedY },
    }
end

local soundTriggerSizes = {
    { "Tiny", 16, 16 }, { "Small", 32, 32 }, { "Big", 128, 128 }, { "Huge", 256, 256 }, { "Wide", 100, 32 },
    { "Tall", 32, 100 }
}

local function soundTriggerOverlay(obj)
    local width, height = 64, 64
    for _, size in ipairs(soundTriggerSizes) do
        if obj.logic:find(size[1], 1, true) then
            width, height = size[2], size[3]
            break
        end
    end
    return { { kind = "area", x1 = obj.x - width, y1 = obj.y - height, x2 = obj.x + width, y2 = obj.y + height } }
end

local function ambientOverlay(obj)
    local areas = {}
    local first = { x1 = obj.minX, y1 = obj.minY, x2 = obj.maxX, y2 = obj.maxY }
    if not rectIsEmpty(first) then areas[#areas + 1] = first end
    if not rectIsEmpty(obj.attackRect) then areas[#areas + 1] = obj.attackRect end
    if #areas == 2 then
        areas[1].color, areas[1].text = 0xAAFF0000, "EditObj_Dialog.SoundRect_1"
        areas[2].color, areas[2].text = 0xAA00FF00, "EditObj_Dialog.SoundRect_2"
    end
    for _, area in ipairs(areas) do area.kind = "area" end
    return areas
end

local function spotAmbientOverlay(obj, ctx)
    return {
        areaOf({
            x1 = math.max(0, obj.x - 640), y1 = math.max(0, obj.y - 640),
            x2 = math.min(ctx.planeWidth, obj.x + 640), y2 = math.min(ctx.planeHeight, obj.y + 640)
        })
    }
end

local function springboardOverlay(obj, ctx)
    local height = obj.maxY == 0 and 450 or obj.maxY
    local top = obj.y - height
    return {
        { kind = "area", x1 = 0, y1 = top, x2 = 0, y2 = 0, fill = false },
        { kind = "arrow", x1 = obj.x, y1 = ctx.bounds.y1, x2 = obj.x, y2 = top },
        { kind = "text", x1 = obj.x, y1 = top, text = "EditObj_SpringBoard.OverlayValue", values = { height } },
    }
end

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
    { id = "pathElevator", logics = { "PathElevator" }, editor = "pathElevator" },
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
        traits = { "treasure", "container" }, contents = contents({ all = true })
    },
    {
        id = "breakPlank", logics = { "BreakPlank" }, editor = "breakPlank",
        sprite = function(obj) return { copies = obj.width, stepX = 64 } end
    },
    {
        id = "crate", logics = { "FrontCrate", "BehindCrate" }, editor = "crate",
        traits = { "treasure", "container" }, contents = contents({ default = 33 })
    },
    {
        id = "crateStack", logics = { "FrontStackedCrates", "BackStackedCrates" }, editor = "crate",
        traits = { "treasure", "container" }, contents = contents({ all = true }), sprite = crateStack
    },
    { id = "treasure", logics = { "GlitterlessPowerup", "TreasurePowerup" }, editor = "treasure" },
    { id = "rope", logics = { "AniRope" }, editor = "rope" },
    { id = "stillRope", logics = { "DoNothing" }, imageSets = { "LEVEL_ROPE" }, editor = "rope" },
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
        id = "groundBlower", logics = { "GroundBlower" }, imageSets = { "LEVEL_BLOWING1" }, editor = "springboard",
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
        editor = "elevator"
    },
    {
        id = "crabNest", logics = { "CrabNest" }, editor = "crabNest", traits = { "treasure" },
        contents = contents({ needsPowerup = true, all = true, stopAtGap = true })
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
        editor = "enemy", traits = { "enemy", "boss", "treasure" }, contents = contents({ boss = true, all = true })
    },
    {
        id = "tigerGuard", logics = { "TigerGuard" }, editor = "enemy", traits = { "enemy", "treasure" },
        contents = contents({ all = true }),
        sprite = function(obj) return obj.smarts == 1 and { imageSet = "LEVEL_TIGERWHITE" } end
    },
    {
        id = "hermitCrab", logics = { "HermitCrab" }, editor = "enemy", traits = { "enemy", "treasure" },
        contents = contents({}),
        sprite = function(obj) return obj.user1 ~= 0 and { imageSet = "LEVEL_BOMBERCRAB" } end
    },
    {
        id = "enemy",
        logics = {
            "Officer", "Soldier", "RobberThief", "CutThroat", "TownGuard1", "TownGuard2", "RedTailPirate",
            "BearSailor", "PegLeg", "CrazyHook", "Mercat", "Siren", "Chameleon", "Seagull"
        },
        editor = "enemy", traits = { "enemy", "treasure" }, contents = contents({ all = true })
    },
    { id = "smallEnemy", logics = { "Rat", "PunkRat", "Fish" }, editor = "enemy", traits = { "enemy" } },
    { id = "text", logics = { "_WM_TEXT" }, editor = "text" },
}
