-- What the toolbar buttons are and how the objects they add start out. Icons come from the graphics of the game. Values of
-- new objects are the usual ones from the original maps.
local function button(text, icon, logic, imageSet, prepare)
    return {
        imageSet = icon,
        caption = "EditObj_Gruntz." .. text,
        create = function(obj)
            obj.logic = logic
            obj.imageSet = imageSet or icon
            placeOnTile(obj)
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

local wormhole = button("Teleporter", "GAME_WORMHOLE", "Teleporter", nil, function(obj)
    obj.speedX, obj.speedY = -1, -1 -- no destination yet
end)
wormhole.frame = 15 -- the first images are only a few pixels big

return {
    grunt = button("Grunt", "GRUNTZ_NORMALGRUNT_SOUTH_IDLE", "GruntStartingPoint", "GAME_WAPWORLDONLY_TRIGGER"),
    creationPoint = button("CreationPoint", "GAME_GRUNTCREATIONPOINT", "GruntCreationPoint", nil, withoutTile()),

    pickup = button("Pickup", "GAME_INGAMEICONZ_TOOLZ_BOMBZ", "InGameIcon"),
    covered = button("Covered", "GAME_BRICKBREAK", "CoveredPowerup", "GAME_WAPWORLDONLY_TRIGGER"),
    giantRock = button("GiantRock", "LEVEL_ROCKBREAK", "GiantRock", "GAME_WAPWORLDONLY_ROCK"),

    teleporter = wormhole,
    rollingBall = button("RollingBall", "LEVEL_ROLLINGBALL_EAST", "RollingBall", nil, withoutTile(function(obj)
        obj.speed = 300
    end)),

    flag = button("Flag", "GAME_FORTRESSFLAGZ_KING", "FortressFlag", nil, withoutTile()),
    exit = button("Exit", "LEVEL_FORT", "ExitTrigger", nil, withoutTile()),
}
