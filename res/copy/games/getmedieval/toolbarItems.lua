-- What the toolbar buttons are and how the objects they add start out. Icons are the images of these objects.
local function button(text, logic, imageSet, values, prepare)
    return {
        imageSet = imageSet,
        caption = "EditObj_GetMedieval." .. text,
        create = function(obj)
            obj.logic = logic
            obj.imageSet = imageSet
            for name, value in pairs(values or {}) do obj[name] = value end
            if prepare then prepare(obj) end
        end,
    }
end

-- An object without any settings.
local function simple(text, logic, imageSet)
    local result = button(text, logic, imageSet)
    result.openEditor = false
    return result
end

-- The image of a door on the map is only a caption.
local door = button("Door", "HorzDoor", "GAME_DOORS_HORZDOOR")
door.imageSet = "DUNGEON_HORZDOOR_BEGDOORPIECE"

return {
    item = button("Item", "Powerup", "GAME_POWERUPS_TREASURE1"),
    chest = button("Chest", "TreasureChest", "GAME_POWERUPS_TREASURECHEST", { powerup = 1 }),

    enemy = button("Enemy", "Orc", "ENEMIES_ORC_SOUTH_WALK"),
    spawner = button("Spawner", "Spawner", "ENEMIES_ORCSPAWNER", {
        name = "Orc", z = 200, userRect1 = { x1 = 1, y1 = 0, x2 = 1, y2 = 1 }
    }),
    curse = button("Curse", "Curse", "ENEMIES_CURSE_SOUTH_WALK", { powerup = 100, smarts = 30000 }),

    stunPlate = simple("StunPlate", "StunPlate", "GAME_STUNPLATE"),
    tarPit = simple("TarPit", "TarPit", "ENEMIES_TARPIT_SOUTH_WALK"),
    lavaPit = simple("LavaPit", "LavaPit", "ENEMIES_LAVAPIT_SOUTH_WALK"),

    door = door,
    doorTrigger = button("DoorTrigger", "DoorTrigger", "GAME_DOORTRIGGER_IDLE1", { smarts = -1 }), -- no door yet
    teleporter = button("Teleporter", "Teleporter", "GAME_TELEPORTERS", nil, function(obj)
        obj.speedX, obj.speedY = obj.x, obj.y -- no destination yet
    end),
    exit = simple("Exit", "EndOfLevel", "GAME_ENDOFLEVEL"),
}
