-- What the toolbar buttons are and how the objects they add start out. Icons are in the toolbar directory. Values of new
-- objects are the usual ones from the original maps.
local fields = include("fields")

local function button(text, logic, imageSet, prepare)
    return {
        caption = "EditObj_Gruntz." .. text,
        create = function(obj)
            obj.logic = logic
            obj.imageSet = imageSet
            fields.placeOnTile(obj)
            if prepare then prepare(obj) end
        end,
    }
end

-- These don't keep their place in other parameters.
local function withoutTile(prepare)
    return function(obj)
        obj.speedX, obj.speedY = 0, 0
        if prepare then prepare(obj) end
    end
end

-- These lead somewhere, but not yet.
local function unset(...)
    local params = { ... }
    return function(obj)
        for _, param in ipairs(params) do obj[param] = -1 end
    end
end

local marker = "GAME_WAPWORLDONLY_TRIGGER"

return {
    grunt = button("Grunt", "GruntStartingPoint", marker),
    creationPoint = button("CreationPoint", "GruntCreationPoint", "GAME_GRUNTCREATIONPOINT", withoutTile()),

    pickup = button("Pickup", "InGameIcon", "GAME_INGAMEICONZ_TOOLZ_BOMBZ"),
    covered = button("Covered", "CoveredPowerup", marker),
    giantRock = button("GiantRock", "GiantRock", "GAME_WAPWORLDONLY_ROCK"),

    switch = button("Switch", "TileTriggerSwitch", "GAME_WAPWORLDONLY_SWITCH"),
    trigger = button("Trigger", "TileTrigger", marker, withoutTile()),
    secretTrigger = button("SecretTrigger", "TileSecretTrigger", marker, withoutTile()),
    checkpoint = button("Checkpoint", "CheckpointTrigger", "GAME_CHECKPOINTFLAG", withoutTile()),

    teleporter = button("Teleporter", "Teleporter", "GAME_WORMHOLE", unset("speedX", "speedY")),
    secretTeleporter = button("SecretTeleporter", "SecretTeleporterTrigger", marker, function(obj)
        unset("score", "points", "powerup", "damage", "speedX", "speedY")(obj)
        obj.speed = 10000
    end),
    rollingBall = button("RollingBall", "RollingBall", "LEVEL_ROLLINGBALL_EAST", withoutTile(function(obj)
        obj.speed = 300
    end)),
    hazard = button("Hazard", "StaticHazard", "LEVEL_STATICHAZARD", withoutTile(function(obj) obj.damage = 2000 end)),
    cloud = button("PathHazard", "RainCloud", "LEVEL_RAINCLOUD", withoutTile()),

    text = button("Text", "InGameText", "GAME_HELPBOX", withoutTile()),
    brick = button("Brick", "Brickz", "GAME_WAPWORLDONLY_BRICK", withoutTile(function(obj)
        obj.moveRect = { x1 = 1, y1 = 0, x2 = 0, y2 = 0 }
    end)),
    decoration = {
        caption = "EditObj_Gruntz.Decoration",
        create = function(obj)
            obj.logic = "EyeCandy"
            fields.center(obj)
        end,
    },

    flag = button("Flag", "FortressFlag", "GAME_FORTRESSFLAGZ_KING", withoutTile()),
    exit = button("Exit", "ExitTrigger", "LEVEL_FORT", withoutTile()),
}
