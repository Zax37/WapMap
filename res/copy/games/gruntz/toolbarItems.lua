-- What the toolbar buttons are and how the objects they add start out. Icons are in the toolbar directory. Values of new
-- objects are the usual ones from the original maps.
local function button(text, logic, imageSet, prepare)
    return {
        caption = "EditObj_Gruntz." .. text,
        create = function(obj)
            obj.logic = logic
            obj.imageSet = imageSet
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

local wormhole = button("Teleporter", "Teleporter", "GAME_WORMHOLE", function(obj)
    obj.speedX, obj.speedY = -1, -1 -- no destination yet
end)

return {
    grunt = button("Grunt", "GruntStartingPoint", "GAME_WAPWORLDONLY_TRIGGER"),
    creationPoint = button("CreationPoint", "GruntCreationPoint", "GAME_GRUNTCREATIONPOINT", withoutTile()),

    pickup = button("Pickup", "InGameIcon", "GAME_INGAMEICONZ_TOOLZ_BOMBZ"),
    covered = button("Covered", "CoveredPowerup", "GAME_WAPWORLDONLY_TRIGGER"),
    giantRock = button("GiantRock", "GiantRock", "GAME_WAPWORLDONLY_ROCK"),

    teleporter = wormhole,
    rollingBall = button("RollingBall", "RollingBall", "LEVEL_ROLLINGBALL_EAST", withoutTile(function(obj)
        obj.speed = 300
    end)),

    flag = button("Flag", "FortressFlag", "GAME_FORTRESSFLAGZ_KING", withoutTile()),
    exit = button("Exit", "ExitTrigger", "LEVEL_FORT", withoutTile()),
}
