-- What the toolbar buttons are and how the objects they add start out.
local function button(icon, text, logic, imageSet, values, prepare)
    return {
        icon = icon,
        caption = "EditObj_GetMedieval." .. text,
        tooltip = "EditObj_GetMedieval." .. text,
        create = function(obj)
            obj.logic = logic
            obj.imageSet = imageSet
            for name, value in pairs(values or {}) do obj[name] = value end
            if prepare then prepare(obj) end
        end,
    }
end

return {
    item = button("PowerUp", "Item", "Powerup", "GAME_POWERUPS_TREASURE1"),
    chest = button("Treasure", "Chest", "TreasureChest", "GAME_POWERUPS_TREASURECHEST", { powerup = 1 }),
    enemy = button("Enemy", "Enemy", "Orc", "ENEMIES_ORC_SOUTH_WALK"),
    spawner = button("CrabNest", "Spawner", "Spawner", "ENEMIES_ORCSPAWNER", {
        name = "Orc", z = 200, userRect1 = { x1 = 1, y1 = 0, x2 = 1, y2 = 1 }
    }),
    door = button("Lock", "Door", "HorzDoor", "GAME_DOORS_HORZDOOR"),
    doorTrigger = button("TogglePeg", "DoorTrigger", "DoorTrigger", "GAME_DOORTRIGGER_IDLE1", { smarts = -1 }), -- no door yet
    teleporter = button("Warp", "Teleporter", "Teleporter", "GAME_TELEPORTERS", nil, function(obj)
        obj.speedX, obj.speedY = obj.x, obj.y -- no destination yet
    end),
}
