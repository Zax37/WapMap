-- What the toolbar buttons are and how the objects they add start out. A new object already has a position (x, y)
-- and i = -1. With openEditor = false it sticks to the cursor instead of opening an editor.

local noDraw = 1

-- An area around the object, kept inside the plane.
local function around(obj, ctx, top, bottom)
    return {
        x1 = math.max(obj.x - 100, 1),
        y1 = top,
        x2 = math.min(obj.x + 100, ctx.planeWidth - 1),
        y2 = bottom,
    }
end

return {
    crumblingPeg = {
        icon = "CrumblinPeg",
        menuIcon = "CrumblingPeg",
        caption = "ContextNewObj.CrumblingPeg",
        tooltip = "Tooltip.45",
        levels = { 1, 3, 4, 6, 7, 10, 12, 13, 14 },
        create = function(obj, ctx)
            obj.logic = "CrumblingPeg"
            obj.imageSet = levelInfo(ctx.level).crumblingPeg or ""
        end,
    },
    breakPlank = {
        icon = "BreakPlank",
        caption = "ContextNewObj.BreakPlank",
        tooltip = "Tooltip.46",
        levels = { 5, 11 },
        create = function(obj)
            obj.logic = "BreakPlank"
            obj.imageSet = "LEVEL_BREAKPLANK"
            obj.counter = 500
        end,
    },
    togglePeg = {
        icon = "TogglePeg",
        caption = "ContextNewObj.TogglePeg",
        tooltip = "Tooltip.47",
        levels = { 1, 2, 5, 8, 10, 11, 12, 13, 14 },
        create = function(obj)
            obj.logic = "TogglePeg"
        end,
    },
    elevator = {
        icon = "Elevator",
        caption = "ContextNewObj.Elevator",
        tooltip = "Tooltip.48",
        create = function(obj, ctx)
            obj.logic = "Elevator"
            obj.imageSet = levelInfo(ctx.level).elevator
            obj.minX = obj.x
            obj.maxX = obj.x + 150
        end,
    },
    pathElevator = {
        icon = "ElevatorPath",
        caption = "ContextNewObj.PathElevator",
        tooltip = "Tooltip.49",
        create = function(obj, ctx)
            obj.logic = "PathElevator"
            obj.imageSet = levelInfo(ctx.level).elevator
            obj.moveRect = { x1 = 2, y1 = 100 } -- first step: direction and distance
        end,
    },
    springboard = {
        icon = "SpringBoard",
        caption = "ContextNewObj.SpringBoard",
        tooltip = "Tooltip.50",
        levels = { 4, 6, 7, 9, 12, 13 },
        create = function(obj, ctx)
            local level = levelInfo(ctx.level)
            obj.logic = level.springboardLogic
            obj.imageSet = level.springboard or ""
        end,
    },
    rope = {
        icon = "Rope",
        caption = "ContextNewObj.Rope",
        tooltip = "Tooltip.51",
        levels = { 3, 6, 8, 9, 10, 13, 14 },
        create = function(obj)
            obj.logic = "AniRope"
            obj.imageSet = "LEVEL_ROPE"
        end,
    },
    treasure = {
        icon = "Treasure",
        caption = "ContextNewObj.Treasure",
        tooltip = "Tooltip.52",
        create = function(obj)
            obj.logic = "GlitterlessPowerup"
            obj.imageSet = "GAME_TREASURE_COINS"
        end,
    },
    health = {
        icon = "Health",
        caption = "ContextNewObj.Health",
        tooltip = "Tooltip.53",
        create = function(obj)
            obj.logic = "HealthPowerup"
            obj.imageSet = "LEVEL_HEALTH"
        end,
    },
    powerup = {
        icon = "PowerUp",
        caption = "ContextNewObj.Catnip",
        tooltip = "Tooltip.54",
        create = function(obj)
            obj.logic = "SpecialPowerup"
            obj.imageSet = "GAME_POWERUPS_EXTRALIFE"
        end,
    },
    curse = {
        icon = "Curse",
        caption = "ContextNewObj.Curse",
        tooltip = "Tooltip.55",
        create = function(obj)
            obj.logic = "CursePowerup"
        end,
    },
    crate = {
        icon = "Crate",
        caption = "ContextNewObj.Crate",
        tooltip = "Tooltip.56",
        levels = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 14 },
        create = function(obj, ctx)
            obj.logic = "FrontCrate"
            obj.imageSet = levelInfo(ctx.level).crate
        end,
    },
    statue = {
        icon = "Statue",
        caption = "ContextNewObj.Statue",
        tooltip = "Tooltip.57",
        levels = { 5 },
        create = function(obj)
            obj.logic = "BehindStatue"
            obj.imageSet = "LEVEL_STATUE"
        end,
    },
    enemy = {
        icon = "Enemy",
        caption = "ContextNewObj.Enemy",
        tooltip = "Tooltip.58",
        create = function(obj, ctx)
            setEnemy(obj, levelInfo(ctx.level).enemies[1])
        end,
    },
    powderKeg = {
        icon = "PowderKeg",
        caption = "ContextNewObj.PowderKeg",
        tooltip = "Tooltip.59",
        levels = { 1, 2, 3, 4, 6, 8, 9, 13 },
        openEditor = false,
        create = function(obj)
            obj.logic = "PowderKeg"
            obj.imageSet = "LEVEL_POWDERKEG"
            obj.z = 4020
        end,
    },
    cannon = {
        icon = "CannonWall",
        caption = "ContextNewObj.Cannon",
        tooltip = "Tooltip.60",
        levels = { 2, 9 },
        create = function(obj, ctx)
            local cannon = levelInfo(ctx.level).cannon
            obj.logic = cannon[1]
            obj.imageSet = cannon[2]
        end,
    },
    spikes = {
        icon = "Spikes",
        caption = "ContextNewObj.Spikes",
        tooltip = "Tooltip.61",
        levels = { 3, 4, 9, 10, 12, 13, 14 },
        create = function(obj, ctx)
            local level = levelInfo(ctx.level)
            obj.logic = level.saws and "SawBlade" or "FloorSpike"
            obj.imageSet = level.spikes[1]
        end,
    },
    projectile = {
        icon = "Projectile",
        caption = "ContextNewObj.Projectile",
        tooltip = "Tooltip.62",
        levels = { 9, 10, 13, 14 },
        create = function(obj, ctx)
            local shooter = levelInfo(ctx.level).projectile
            obj.logic = "TProjectile"
            obj.imageSet = shooter
            obj.anim = shooter
            obj.speed = 500
            obj.direction = 6
            obj.user1 = 1
        end,
    },
    crabNest = {
        icon = "CrabNest",
        caption = "ContextNewObj.CrabNest",
        tooltip = "Tooltip.63",
        levels = { 7 },
        create = function(obj)
            obj.logic = "CrabNest"
            obj.imageSet = "LEVEL_SANDHOLE"
        end,
    },
    stalactite = {
        icon = "Stalactite",
        caption = "ContextNewObj.Stalactite",
        tooltip = "Tooltip.65",
        levels = { 12 },
        create = function(obj, ctx)
            obj.logic = "Stalactite"
            obj.imageSet = "LEVEL_PROJECTILES_STALACTITE"
            obj.userRect1 = around(obj, ctx, math.min(obj.y + 100, ctx.planeHeight - 1),
                math.min(obj.y + 300, ctx.planeHeight - 1))
        end,
    },
    laser = {
        icon = "Laser",
        caption = "ContextNewObj.Laser",
        tooltip = "Tooltip.64",
        levels = { 11 },
        create = function(obj)
            obj.logic = "Laser"
            obj.imageSet = "LEVEL_LASER"
            obj.damage = 10
            obj.counter = 1500
        end,
    },
    lavaHand = {
        icon = "LavaHand",
        caption = "ContextNewObj.LavaHand",
        tooltip = "Tooltip.75",
        levels = { 14 },
        create = function(obj)
            obj.logic = "LavaHand"
            obj.imageSet = "LEVEL_LAVAHAND"
            obj.smarts = 3 -- throws
            obj.speed = 2000 -- delay
        end,
    },
    decoration = {
        icon = "Decoration",
        caption = "ContextNewObj.EyeCandy",
        tooltip = "Tooltip.66",
        create = function(obj)
            obj.logic = "DoNothing"
            obj.z = 990
        end,
    },
    text = {
        icon = "Text",
        caption = "ContextNewObj.Text",
        tooltip = "Tooltip.67",
        create = function(obj)
            obj.logic = "_WM_TEXT"
        end,
    },
    shake = {
        icon = "Shake",
        caption = "ContextNewObj.Shake",
        tooltip = "Tooltip.68",
        create = function(obj, ctx)
            obj.logic = "Shake"
            obj.imageSet = "GAME_SOUNDICON"
            obj.drawFlags = noDraw
            obj.attackRect = around(obj, ctx, math.max(obj.y - 100, 1), math.min(obj.y + 100, ctx.planeHeight - 1))
        end,
    },
    checkpoint = {
        icon = "Flag",
        caption = "ContextNewObj.Checkpoint",
        tooltip = "Tooltip.69",
        create = function(obj)
            obj.logic = "Checkpoint"
            obj.imageSet = "GAME_CHECKPOINTFLAG"
        end,
    },
    warp = {
        icon = "Warp",
        caption = "ContextNewObj.Warp",
        tooltip = "Tooltip.70",
        create = function(obj)
            obj.logic = "SpecialPowerup"
            obj.imageSet = "GAME_WARP"
        end,
    },
    soundTrigger = {
        icon = "Exclamation",
        caption = "ContextNewObj.Dialog",
        tooltip = "Tooltip.71",
        create = function(obj)
            obj.logic = "SoundTrigger"
            obj.imageSet = "GAME_SOUNDICON"
            obj.drawFlags = noDraw
        end,
    },
    sound = {
        icon = "Music",
        caption = "ContextNewObj.Sound",
        tooltip = "Tooltip.72",
        create = function(obj)
            obj.logic = "GlobalAmbientSound"
            obj.imageSet = "GAME_SOUNDICON"
            obj.drawFlags = noDraw
        end,
    },
    levelEnd = {
        icon = "Map",
        caption = "ContextNewObj.EndOfLevel",
        tooltip = "Tooltip.73",
        levels = { 1, 3, 5, 7, 9, 11 },
        openEditor = false,
        create = function(obj)
            obj.logic = "EndOfLevelPowerup"
            obj.imageSet = "GAME_MAPPIECE"
            obj.z = 1000
        end,
    },
}
